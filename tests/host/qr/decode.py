"""Decode the QR test images with OpenCV (both readers): every code made
by src/qr.c must read back as the text it was made from."""
import sys, os, cv2
out = sys.argv[1]
std, aru = cv2.QRCodeDetector(), cv2.QRCodeDetectorAruco()
src0 = ["https://github.com/RoHo-3/Vintage_Mac/issues", "a", "HELLO",
        "https://en.wikipedia.org/wiki/Macintosh_SE/30",
        "https://www.example.com/a/rather/long/path/to/some/article?with=query&and=more",
        "https://archive.org/details/some-very-long-identifier-for-a-vintage-mac-manual-scan-1989-edition-complete",
        "https://example.com/" + "0123456789" * 18 + "0"]
cases = [(f"q{i}.pgm", s) for i, s in enumerate(src0)]
for name in ("v.txt", "w.txt"):
    p = os.path.join(out, name)
    if os.path.exists(p):
        lines = [l for l in open(p).read().split("\n") if l]
        prefix = "v" if name == "v.txt" else "w"
        for i, s in enumerate(lines):
            for img in sorted(f for f in os.listdir(out) if f.startswith(f"{prefix}{i}") and f.endswith(".pgm")):
                cases.append((img, s))
bad = 0
for img, want in cases:
    im = cv2.imread(os.path.join(out, img), 0)
    if im is None: print("missing", img); bad += 1; continue
    a, _, _ = std.detectAndDecode(im)
    b, _, _ = aru.detectAndDecode(im)
    if want not in (a, b): print("FAIL", img); bad += 1
print(len(cases) - bad, "of", len(cases), "decode")
sys.exit(1 if bad else 0)
