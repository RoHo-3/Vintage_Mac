/*
 * Golden layout snapshots: the regression net for everything the editor
 * shows. Each sample in samples/ is loaded into the real text buffer,
 * Markdown parser and layout (at a fixed 420-px column, 6 px a character)
 * and every display line is written out: where it starts and ends, its
 * level and block (kind, quote, list depth, fence), and each character's
 * style flags, parsed with the caret away (markers hidden) and with the
 * caret in the paragraph (markers shown). run.sh compares this with
 * expected/<sample>.txt; any difference fails the run. After a deliberate
 * change, `run.sh --update` rewrites the goldens and the diff is reviewed.
 *
 *   snap samples/headings.md > out.txt
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "textbuf.h"
#include "layout.h"
#include "markdown.h"

static short Measure(short level, unsigned char sty, unsigned char c)
{
    (void)level; (void)sty; (void)c;
    return 6;                            /* even widths: fonts don't matter */
}

static void Flags(const unsigned char *sty, long n, char *out)
{
    static const char hex[] = "0123456789abcdef";
    long i;
    for (i = 0; i < n; i++) {
        out[2 * i] = hex[sty[i] >> 4];
        out[2 * i + 1] = hex[sty[i] & 15];
    }
    out[2 * n] = 0;
}

int main(int argc, char **argv)
{
    static char buf[200000], line[4000], hexs[8000];
    FILE *f;
    long n, i, k, count;
    if (argc < 2) { fprintf(stderr, "usage: snap file.md\n"); return 2; }
    f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 2; }
    n = (long)fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    for (i = 0; i < n; i++) if (buf[i] == '\n') buf[i] = '\r';   /* Mac line ends */
    if (!TB_Init(n + 4096)) return 3;
    TB_Replace(0, 0, buf, n);
    if (!LY_Init(420, Measure) || !LY_Rebuild()) return 3;
    count = LY_Count();
    printf("# %s: %ld chars, %ld lines\n", argv[1], n, count);
    for (k = 0; k < count; k++) {
        long s = LY_Start(k), e = LY_End(k), ps = MD_ParaStart(s), pe = MD_ParaEnd(s);
        unsigned char blk = LY_Block(k);
        short lvl;
        const unsigned char *sty;
        long len = e - s;
        if (len > (long)sizeof line - 1) len = sizeof line - 1;
        TB_Copy(s, len, line);
        line[len] = 0;
        for (i = 0; i < len; i++) if ((unsigned char)line[i] < 32) line[i] = '~';
        printf("L%ld %ld-%ld%s lvl=%d kind=%d q=%d ld=%d fo=%d%s%s |%s|\n", k, s, e,
               LY_IsParaStart(k) ? " P" : "", LY_Level(k), MD_KIND(blk), MD_QUOTE(blk),
               MD_LISTDEPTH(blk), MD_FENCEOPEN(blk) ? 1 : 0,
#ifdef HAVE_LY_TABLE
               LY_Table(k) ? " TABLE" : "",
#else
               "",
#endif
#ifdef HAVE_LY_IMAGE
               LY_Image(k) ? " IMAGE" : "",
#else
               "",
#endif
               line);
        if (LY_IsParaStart(k) && pe > ps && pe - ps < 3900) {
            MD_SetCaret(-1);
            MD_Invalidate();
            sty = MD_Parse(ps, pe, false, &lvl);
            if (sty) { Flags(sty, pe - ps, hexs); printf("  away  %s\n", hexs); }
            MD_SetCaret(pe);
            MD_Invalidate();
            sty = MD_Parse(ps, pe, true, &lvl);
            if (sty) { Flags(sty, pe - ps, hexs); printf("  caret %s\n", hexs); }
            MD_SetCaret(-1);
            MD_Invalidate();
        }
    }
    return 0;
}
