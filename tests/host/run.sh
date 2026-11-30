#!/bin/sh
# Host regression suite: everything that can run on a modern computer.
#
#   tests/host/run.sh            build and run every test; exit 1 on any failure
#   tests/host/run.sh --update   rewrite the golden layout snapshots (then
#                                review `git diff tests/host/golden/expected`)
#
# Runs in CI on every push (.github/workflows). Each test is built with
# AddressSanitizer and UndefinedBehaviorSanitizer, so a memory error fails
# it even when its own checks pass.
#
# What it covers:
#   editor/   the editor, layout and Markdown parser driven by keys and
#             edits (typing, undo, find, formatting, lists, smart typing,
#             two random-edit fuzzers)
#   chrome/   the footer: word and minute goals, the live word count
#   links/    link parsing and paths
#   qr/       the QR encoder (decoded with OpenCV when it's installed)
#   golden/   layout snapshots of every Markdown feature (samples/ against
#             expected/): any change in how a document is shown fails here
set -u
cd "$(dirname "$0")"
H=$(pwd)
S=$H/../../src
OUT=${TMPDIR:-/tmp}/macmdwrite-host
mkdir -p "$OUT"
CC=${CC:-gcc}
SAN="-std=gnu11 -Wno-error=implicit-function-declaration -Wno-error=incompatible-pointer-types -Wno-error=int-conversion -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=undefined"
INC="-I$H/stubs/mac -I$S"
EDITOR_SRC="$S/editor.c $S/textbuf.c $S/layout.c $S/markdown.c $S/encoding.c $H/stubs/qdstub.c"
UPDATE=0
[ "${1:-}" = "--update" ] && UPDATE=1
pass=0; fail=0; failed=""

ok()   { pass=$((pass + 1)); printf '  ok    %s\n' "$1"; }
bad()  { fail=$((fail + 1)); failed="$failed $1"; printf '  FAIL  %s\n' "$1"; }

run() {  # name, binary, [timeout seconds]
    log="$OUT/$(echo "$1" | tr / _).log"
    if timeout "${3:-300}" "$2" >"$log" 2>&1; then ok "$1"; else bad "$1"; tail -5 "$log" | sed 's/^/        /'; fi
}

echo "editor"
for f in editor/*.c; do
    t=$(basename "$f" .c)
    if $CC $SAN -w $INC -o "$OUT/ed_$t" "$f" $EDITOR_SRC 2>"$OUT/ed_$t.build"; then
        run "editor/$t" "$OUT/ed_$t" 600
    else bad "editor/$t (build)"; head -5 "$OUT/ed_$t.build" | sed 's/^/        /'; fi
done

echo "chrome"
CHR_SRC="$S/textbuf.c $H/stubs/qdstub_chr.c $H/stubs/chrstub.c"
if $CC $SAN -w $INC -o "$OUT/chr" chrome/chr.c $S/chrome.c $CHR_SRC 2>"$OUT/chr.build"; then run chrome/chr "$OUT/chr"; else bad "chrome/chr (build)"; fi
for t in chr2 chr3; do
    if $CC $SAN -w $INC -o "$OUT/$t" chrome/$t.c chrome/chrtest.c $CHR_SRC 2>"$OUT/$t.build"; then run "chrome/$t" "$OUT/$t"; else bad "chrome/$t (build)"; fi
done

echo "links"
if $CC $SAN -w -o "$OUT/links" links/t.c 2>"$OUT/links.build"; then
    if "$OUT/links" 2>&1 | tee "$OUT/links.log" | grep -q "all pass"; then ok links; else bad links; tail -5 "$OUT/links.log"; fi
else bad "links (build)"; fi

echo "relink"
if $CC $SAN -w $INC -DRELINK_HOST_TEST -o "$OUT/relink" relink/t.c $S/relink.c $S/encoding.c $S/textbuf.c 2>"$OUT/relink.build"; then
    if "$OUT/relink" >"$OUT/relink.log" 2>&1; then ok "relink (links follow renames)"; else bad relink; tail -8 "$OUT/relink.log" | sed 's/^/        /'; fi
else bad "relink (build)"; head -8 "$OUT/relink.build"; fi

echo "ask"
python3 ask/gen.py $S/commands.c "$OUT/cmds.inc"
if $CC $SAN -w -DASK_HOST_TEST -I$S -I"$OUT" -o "$OUT/ask" ask/t.c $S/ask.c 2>"$OUT/ask.build"; then
    if "$OUT/ask" >"$OUT/ask.log" 2>&1; then ok "ask (how do I...)"; else bad ask; tail -8 "$OUT/ask.log" | sed 's/^/        /'; fi
else bad "ask (build)"; head -8 "$OUT/ask.build"; fi

echo "export"
if $CC $SAN -w -DEXPORT_HOST_TEST $INC -o "$OUT/export" export/t.c $S/export.c $S/textbuf.c $S/markdown.c $S/encoding.c $H/stubs/qdstub.c 2>"$OUT/export.build"; then
    if "$OUT/export" >"$OUT/export.log" 2>&1; then ok "export (text, RTF, Fountain)"; else bad export; tail -8 "$OUT/export.log" | sed 's/^/        /'; fi
else bad "export (build)"; head -8 "$OUT/export.build"; fi

echo "journal"
if $CC $SAN -w $INC -o "$OUT/journal" journal/t.c $S/journal.c $S/textbuf.c 2>"$OUT/journal.build"; then
    if (cd "$OUT" && timeout 300 ./journal >journal.log 2>&1); then ok "journal (History versions)"; tail -1 "$OUT/journal.log" | sed 's/^/        /'; grep versions "$OUT/journal.log" | sed 's/^/        /'
    else bad journal; tail -5 "$OUT/journal.log" | sed 's/^/        /'; fi
else bad "journal (build)"; head -8 "$OUT/journal.build"; fi

echo "qr"
for t in t t2 t3; do
    if $CC $SAN -w -o "$OUT/qr_$t" qr/$t.c 2>"$OUT/qr_$t.build"; then
        (cd "$OUT" && timeout 120 "./qr_$t" >"qr_$t.log" 2>&1) && ok "qr/$t encodes" || bad "qr/$t"
    else bad "qr/$t (build)"; fi
done
if python3 -c "import cv2" 2>/dev/null; then
    if python3 "$H/qr/decode.py" "$OUT"; then ok "qr decodes (OpenCV)"; else bad "qr decodes (OpenCV)"; fi
else
    echo "  skip  qr decode (no OpenCV)"
fi

echo "golden"
if $CC $SAN -w $INC -DHAVE_LY_TABLE -DHAVE_LY_IMAGE -o "$OUT/snap" golden/snap.c $S/textbuf.c $S/layout.c $S/markdown.c $S/encoding.c $H/stubs/qdstub.c 2>"$OUT/snap.build"; then
    for s in golden/samples/*.md; do
        n=$(basename "$s" .md)
        "$OUT/snap" "$s" >"$OUT/golden_$n.txt" 2>&1
        if [ $UPDATE = 1 ]; then
            cp "$OUT/golden_$n.txt" "golden/expected/$n.txt"; echo "  wrote golden/expected/$n.txt"
        elif [ ! -f "golden/expected/$n.txt" ]; then
            bad "golden/$n (no expected file: run --update and review)"
        elif diff -u "golden/expected/$n.txt" "$OUT/golden_$n.txt" >"$OUT/golden_$n.diff"; then
            ok "golden/$n"
        else
            bad "golden/$n"; head -30 "$OUT/golden_$n.diff" | sed 's/^/        /'
        fi
    done
else bad "golden (build)"; head -5 "$OUT/snap.build"; fi

echo
echo "$pass passed, $fail failed"
[ $fail = 0 ] || { echo "failed:$failed"; exit 1; }
