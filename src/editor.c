#include "editor.h"
#include "textbuf.h"
#include "layout.h"
#include "markdown.h"
#include "encoding.h"
#include "chrome.h"
#include "journal.h"

#include <Fonts.h>
#include <stdlib.h>
#include <Memory.h>
#include <ToolUtils.h>
#include <OSUtils.h>

/* ---- geometry (see docs/DESIGN.md) ------------------------------------ */

#define kFontMDW      200        /* MDW Mono; +1 bold, +2 italic, +3 both */
#define kFontMonaco   4          /* fallback if our font is missing */
#define kLeft         46         /* left margin */
#define kColumnW      420        /* text column width */
#define kTopPadBase   24
static short gTopPad = kTopPadBase;     /* more while the find bar is open */
static short gInset;                     /* the find bar's share of it */
static Boolean gViewing, gWantDiffs;     /* (defined below with the viewing code) */
#define kFrameL (kLeft - 24)              /* a past version's border, left and */
#define kFrameR (kLeft + kColumnW + 21)   /* right (outer lines) */
#define kBand 12                         /* a past version: the frame's top and
                                            bottom bands, as at the sides */
static Boolean gFramed;                  /* the find bar is open: a window */
static short ViewBand(void) { return gFramed ? kBand : 0; }
#define kTopPad       gTopPad
#define kBottomPad    14
#define kBlinkTicks   30
#define kDoubleTicks  30
#define kBufferSize   (384L * 1024)
#define kMaxUndo      64
#define kRunMax       256

/* body (0) and heading levels 1-6: size, then metrics measured at init */
/* One font and body size for the whole app; headings scale from the body
   and snap to sizes the font really has (crisp bitmaps, or TrueType). */
static short gSize[8] = { 10, 20, 16, 14, 12, 12, 10, 9 };   /* [7]: table rows, Monaco */
static short gFontID;                    /* 0: MDW Mono (our families) */
#define kSize gSize
#define kTableLevel 7                    /* table rows draw as this level */
static short gAsc[8], gLH[8], gCW[8];
static Boolean gHave[8];                 /* that size measured yet? */
static short gOffH;                      /* the offscreen strip's height */
static void Need(short level);
#define Asc(l) (Need(l), gAsc[l])
#define LH(l)  (Need(l), gLH[l])
#define CWm(l) (Need(l), gCW[l])
static short CW(short level, unsigned char sty, unsigned char c);

static WindowPtr gWin;
static Boolean   gShowMarks;            /* per document: Markdown markers visible */
static long  gTop;                       /* first visible line */
static long  gAnchor, gCaret;            /* selection = [min, max) */
static short gGoalX = -1;                /* pixel column kept on up/down */
static Boolean gCaretOn, gActive = true;
static unsigned long gCaretTick, gLastClick;
static long  gLastClickPos = -1;
static Boolean gTyping;                  /* coalesce typing into one undo */
static Boolean gFallbackFont;
static long    gWeight;                 /* autosave change tracking */
static unsigned long gFirstChange, gLastEdit;
static char  gRun[kRunMax];

/* Offscreen strip one line tall: each line is drawn here, then copied to
   the screen in one CopyBits, so lines never flash blank while typing. */
static GrafPort gOffPort;
static BitMap   gOffBits;
static Boolean  gOffOK;

#define SelStart() (gAnchor < gCaret ? gAnchor : gCaret)
#define SelEnd()   (gAnchor < gCaret ? gCaret : gAnchor)
#define HasSel()   (gAnchor != gCaret)

static short Bottom(void) { return gWin->portRect.bottom - kBottomPad - ViewBand(); }
static void ShowCaret(void);

/* ---- undo -------------------------------------------------------------- */

typedef struct {
    char  kind;          /* 'i' inserted text, 'd' deleted text */
    short group;         /* records of one user action share a group */
    long  pos, len, cap;
    char *data;
} UndoRec;

static UndoRec gUndo[kMaxUndo], gRedo[kMaxUndo];
static short gUndoN, gRedoN, gGroup;

static void FreeRec(UndoRec *r)
{
    if (r->data) DisposePtr(r->data);
    r->data = 0;
}

static void ClearRedo(void)
{
    while (gRedoN > 0)
        FreeRec(&gRedo[--gRedoN]);
}

static void PushRec(UndoRec *stack, short *n, UndoRec *r)
{
    if (*n == kMaxUndo) {                /* drop the oldest */
        FreeRec(&stack[0]);
        BlockMove(&stack[1], &stack[0], (kMaxUndo - 1) * sizeof(UndoRec));
        (*n)--;
    }
    stack[(*n)++] = *r;
}

static Boolean MakeRec(UndoRec *r, char kind, long pos, long len, const char *src)
{
    r->kind = kind;
    r->group = gGroup;
    r->pos = pos;
    r->len = len;
    r->cap = len < 32 ? 32 : len;
    r->data = NewPtr(r->cap);
    if (!r->data)
        return false;
    if (src)
        BlockMove(src, r->data, len);
    else
        TB_Copy(pos, len, r->data);
    return true;
}

/* ---- lines and their Markdown styles ----------------------------------- */

typedef struct {
    long  s, e;          /* line text [s, e) */
    long  ps, pe;        /* its paragraph */
    long  prefixEnd;     /* end of a heading's "## " (== ps if none) */
    short level;
    unsigned char blk;   /* MD_Block(): quote, list, rule, code */
    short x0, right;     /* text column for this paragraph, pixels */
    Boolean active;      /* paragraph holds the cursor: markers shown */
    const unsigned char *sty;   /* styles, indexed from ps */
} LineInfo;

static short LineH(long line)
{
    if (line < LY_Count() && LY_Image(line))
        return 2 * LH(0) + 6;            /* the image placeholder's two rows */
    return LH(line < LY_Count() ? LY_Level(line) : 0);
}

/* What decides a line's height: its level, and whether it's an image. */
static short LineKind(long line)
{
    if (line < 0 || line >= LY_Count()) return 0;
    return (short)(LY_Level(line) | (LY_Image(line) ? 16 : 0));
}

static void GetLine(long line, LineInfo *li)
{
    long pl = line;
    short lvl;
    li->s = LY_Start(line);
    li->e = LY_End(line);
    while (pl > 0 && !LY_IsParaStart(pl))
        pl--;
    li->ps = LY_Start(pl);
    li->pe = MD_ParaEnd(li->s);
    li->active = gShowMarks;
    li->sty = MD_Parse(li->ps, li->pe, li->active, &lvl);
    li->level = LY_Table(line) ? kTableLevel : lvl;   /* (7: Monaco) */
    li->blk = MD_Block();
    li->x0 = kLeft + MD_Indent(li->blk);
    li->right = kLeft + kColumnW;
    li->prefixEnd = li->ps;
    if (li->sty)
        while (li->prefixEnd < li->pe && (li->sty[li->prefixEnd - li->ps] & MD_PREFIX))
            li->prefixEnd++;
}

static unsigned char StyleAt(LineInfo *li, long p)
{
    return li->sty ? li->sty[p - li->ps] : 0;
}

/* Pixel x of position p on this line (prefix positions hang left). */
static short XOf(LineInfo *li, long p)
{
    short x = 0, w;
    long q;
    unsigned char st;
    if (p < li->prefixEnd) {             /* in the hanging "## " */
        for (q = p; q < li->prefixEnd; q++)
            x += CW(li->level, 0, TB_Char(q));
        return li->x0 - x;
    }
    for (q = li->s; q < p && q < li->e; q++) {
        st = StyleAt(li, q);
        if (st & MD_HIDDEN) continue;
        w = CW(li->level, st, TB_Char(q));
        if (li->x0 + x + w > li->right) break;
        x += w;
    }
    return li->x0 + x;
}

/* Text position nearest pixel x on this line. */
static long PosAt(LineInfo *li, short x)
{
    short at = li->x0, w;
    long p;
    unsigned char st;
    if (x < li->x0) {
        if (li->active && li->prefixEnd > li->ps && li->s == li->ps) {
            for (p = li->prefixEnd; p > li->ps; p--) {   /* the hanging "##" */
                w = CW(li->level, 0, TB_Char(p - 1));
                if (x >= at - w / 2) return p;
                at -= w;
            }
            return li->ps;
        }
        x = li->x0;
    }
    for (p = li->s; p < li->e; p++) {
        st = StyleAt(li, p);
        if (st & MD_HIDDEN)
            continue;
        w = CW(li->level, st, TB_Char(p));
        if (x < at + w / 2)
            return p;
        at += w;
    }
    return li->e;
}

/* ---- drawing ----------------------------------------------------------- */

static short LineTop(long line)
{
    short y = kTopPad;
    long i;
    for (i = gTop; i < line; i++)
        y += LineH(i);
    return y;
}

static Boolean gCodeRun;                  /* SetFont: inline code (Monaco) */
static Boolean gBackRun;                  /* a run of Backspaces is going on */
static Boolean gMarkRun;                  /* SetFont: Markdown markers (no underline) */

static void SetFont(short level, Boolean isBold, Boolean isItalic)
{
    short f;
    Style face = 0;
    if (level == kTableLevel) {          /* a table row: plain Monaco, so padded
                                            columns line up */
        TextFont(kFontMonaco);
        TextSize(kSize[kTableLevel]);
        TextFace(0);
        return;
    }
    if (level > 0) isBold = true;
    if (gCodeRun && gFontID != 0 && gFontID != kFontMonaco) {
        f = kFontMonaco;                 /* code reads as code in any font */
        if (isBold) face |= bold;
    } else if (gFontID != 0 || gFallbackFont) {   /* a system font */
        f = gFontID != 0 ? gFontID : kFontMonaco;
        if (isBold) face |= bold;
        if (isItalic) face |= italic;
    } else
        f = kFontMDW + (isBold ? 1 : 0) + (isItalic ? 2 : 0);
    if (level == 4 && !gMarkRun)
        face |= underline;               /* H4: the words, not their markers */
    TextFont(f);
    TextSize(kSize[level]);
    TextFace(face);
}

/* ---- measuring: every character's real width (fonts may be proportional) */

static unsigned char *gWTab[8][5];       /* [level][plain,b,i,bi,code] -> 256 widths */

static void ForgetWidths(void)
{
    short l, f;
    for (l = 0; l < 8; l++)
        for (f = 0; f < 5; f++)
            if (gWTab[l][f]) { DisposePtr((Ptr)gWTab[l][f]); gWTab[l][f] = NULL; }
}

static short FaceIndex(unsigned char sty)
{
    if (sty & MD_CODE) return 4;
    return ((sty & MD_BOLD) ? 1 : 0) + ((sty & MD_ITALIC) ? 2 : 0);
}

static unsigned char *Widths(short level, short fi)
{
    unsigned char *t = gWTab[level][fi];
    GrafPtr port;
    short i;
    if (t) return t;
    t = (unsigned char *)NewPtr(256);
    if (!t) return NULL;
    GetPort(&port);
    SetPort(gWin);
    gCodeRun = fi == 4;
    SetFont(level, fi == 1 || fi == 3, fi == 2 || fi == 3);
    gCodeRun = false;
    {   /* a fixed-width font (MDW Mono, Monaco, Courier): one width for all,
           instead of 256 CharWidth calls */
        short w = CharWidth('m');
        if (CharWidth('i') == w && CharWidth('W') == w && CharWidth('.') == w
            && CharWidth(' ') == w) {
            for (i = 0; i < 256; i++) t[i] = (unsigned char)(w > 255 ? 255 : w);
        } else
            for (i = 0; i < 256; i++) {
                short cw = CharWidth((short)i);
                t[i] = (unsigned char)(cw > 255 ? 255 : cw);
            }
    }
    SetPort(port);
    gWTab[level][fi] = t;
    return t;
}

/* The width the screen gives character c (H6 draws capitals). */
static short CW(short level, unsigned char sty, unsigned char c)
{
    unsigned char *t;
    if (level == 6 && c >= 'a' && c <= 'z') c -= 'a' - 'A';
    t = Widths(level, FaceIndex(sty));
    return t ? t[c] : CWm(level);
}

static void DrawRun(short level, unsigned char style, short x, short base, short n)
{
    if (n <= 0) return;
    gCodeRun = (style & MD_CODE) != 0;
    gMarkRun = (style & MD_MARK) != 0;
    SetFont(level, (style & MD_BOLD) != 0, (style & MD_ITALIC) != 0);
    gCodeRun = gMarkRun = false;
    MoveTo(x, base);
    DrawText(gRun, 0, n);
    if (style & MD_LINK) {               /* a link's text: a line under it */
        Point e;
        GetPen(&e);
        MoveTo(x, base + 1);
        LineTo(e.h - 1, base + 1);
        MoveTo(e.h, base);
    }
    if (style & MD_STRIKE) {             /* QuickDraw has no strike style: draw it */
        Point e;
        short y = base - (Asc(level) * 3) / 10;
        GetPen(&e);
        MoveTo(x, y);
        LineTo(e.h - 1, y);
    }
}

/* Block decorations, drawn when the markers are hidden: quote bars on
   every line, the list bullet, number or task box on an item's first line,
   a rule, a fence's dotted line. */
static void DrawBlock(LineInfo *li, short y, short h, short base)
{
    unsigned char b = li->blk;
    short k = MD_KIND(b), d, x, cy;
    Rect r;
    Boolean first = li->s == li->ps;

    for (d = 0; d < MD_QUOTE(b); d++) {
        x = kLeft + d * kQuoteStep;
        SetRect(&r, x, y, x + 2, y + h);
        PaintRect(&r);
    }
    x = li->x0;
    cy = base - (Asc(li->level) * 35) / 100;      /* middle of a lowercase letter */
    if (first && (k == MD_BULLET)) {
        SetRect(&r, x - 11, cy - 2, x - 6, cy + 3);
        if (MD_LISTDEPTH(b) & 1) FrameOval(&r); else PaintOval(&r);
    } else if (first && k == MD_ORDERED) {
        long q = li->ps, e;
        short n = 0, wsum = 0;
        while (q < li->prefixEnd && (TB_Char(q) == ' ' || TB_Char(q) == '>')) q++;
        for (e = q; e < li->prefixEnd && TB_Char(e) != ' ' && n < 12; e++)
            gRun[n++] = TB_Char(e);
        for (d = 0; d < n; d++)
            wsum += CW(li->level, 0, (unsigned char)gRun[d]);
        DrawRun(li->level, 0, x - wsum - 4, base, n);
    } else if (first && (k == MD_TASK || k == MD_TASKDONE)) {
        short sz = Asc(li->level) < 9 ? 9 : Asc(li->level);
        if (sz > 13) sz = 13;
        SetRect(&r, x - sz - 5, base - sz + 1, x - 5, base + 1);
        FrameRect(&r);
        if (k == MD_TASKDONE) {          /* a check mark */
            MoveTo(r.left + 2, r.top + sz / 2);
            LineTo(r.left + sz / 2 - 1, r.bottom - 3);
            LineTo(r.right - 3, r.top + 2);
        }
    } else if (k == MD_RULE) {
        MoveTo(kLeft, y + h / 2);
        LineTo(kLeft + kColumnW - 1, y + h / 2);
    } else if (k == MD_FENCE && li->ps < li->pe) {
        long q = li->ps;
        while (q < li->pe && TB_Char(q) == ' ') q++;
        if (q < li->pe && TB_Char(q) == '`')   /* a code fence, not an underline */
            for (x = kLeft + kCodeIndent; x < kLeft + kColumnW; x += 4) {
                MoveTo(x, y + h / 2);
                LineTo(x, y + h / 2);
            }
    }
}

/* ---- find and version viewing (findbar.c drives these) ---------------- */

static unsigned char gHi[64];            /* boxed wherever it appears; empty: off */
static Boolean gViewing;                 /* a past version shown, read only */
static Ptr     gLive;                    /* the live text, held while viewing */
static long    gLiveLen, gLiveTop, gLiveA, gLiveC;
static unsigned long *gLiveHash;         /* the live paragraphs, sorted */
/* Layouts kept so a view opens and closes without wrapping every line
   again (Robert, 215: Help took seconds to appear): the live document's,
   while a view is up, and the last viewed text's (Help, opened again).
   gLayoutGen changes whenever fonts or Show Markdown do. */
static unsigned long gLayoutGen = 1;
static Ptr      gLiveLY;
static unsigned long gLiveLYGen;
static Ptr      gViewLY;
static unsigned long gViewLYGen, gViewLYHash;
static long     gViewLYLen;
static long    gLiveHashN;
static long   *gDiffPS;                  /* viewed paragraphs not in the live text */
static long    gDiffN;

static unsigned char Fold(unsigned char c)   /* case-blind for A-Z */
{
    return (c >= 'A' && c <= 'Z') ? (unsigned char)(c + 32) : c;
}

static Boolean gMatchTK;                 /* find bar in TK mode: the TK rule */

static Boolean NotLetterAt(long p, long len)
{
    unsigned char c;
    if (p < 0 || p >= len) return true;
    c = TB_Char(p);
    return !((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c >= 0x80);
}

static Boolean MatchAt(long p, const unsigned char *pat, long len)
{
    short i;
    if (gMatchTK)                        /* capital T, K, no letter either side */
        return p + 1 < len && TB_Char(p) == 'T' && TB_Char(p + 1) == 'K'
            && NotLetterAt(p - 1, len) && NotLetterAt(p + 2, len);
    if (!pat[0] || p + pat[0] > len) return false;
    for (i = 1; i <= pat[0]; i++)
        if (Fold(TB_Char(p + i - 1)) != Fold(pat[i])) return false;
    return true;
}

static Boolean ParaDiffers(long ps)
{
    long lo = 0, hi = gDiffN - 1, m;
    while (lo <= hi) {
        m = (lo + hi) / 2;
        if (gDiffPS[m] == ps) return true;
        if (gDiffPS[m] < ps) lo = m + 1; else hi = m - 1;
    }
    return false;
}

static Boolean gWantDiffs;              /* the view is a past version (below) */

/* A past version (History): outside the column, the page is dimmed (the
   same dither as under a blade), with two dotted lines at each edge of
   the column. Drawn into each line as it's composed off-screen, so a
   scroll copies it in with the line: nothing redraws on its own.
   shift: screen y minus port y (the off-screen line starts at 0), to keep
   the dither in phase from line to line. */
static void Margins(short top, short bottom, short shift)
{
    Pattern p;
    Rect r;
    short k, L = kFrameL, R = kFrameR;
    if (bottom <= top) return;
    for (k = 0; k < 8; k++) p.pat[k] = qd.gray.pat[(k + shift) & 7];
    PenPat(&p);                          /* dimmed outside the border */
    SetRect(&r, 0, top, L, bottom); PaintRect(&r);
    SetRect(&r, R + 1, top, gWin->portRect.right - 2, bottom); PaintRect(&r);
    PenNormal();                         /* a modal dialog's border: thin */
    SetRect(&r, L, top, L + 1, bottom); PaintRect(&r);           /* outer, */
    SetRect(&r, L + 3, top, L + 6, bottom); PaintRect(&r);       /* a gap, */
    SetRect(&r, R - 5, top, R - 2, bottom); PaintRect(&r);       /* thick inner */
    SetRect(&r, R, top, R + 1, bottom); PaintRect(&r);
}

/* A past version's frame, top and bottom: the dimmed band right across,
   the two dotted lines turning the corner to meet the sides. They sit
   outside the lines' area, so only a full redraw draws them. */
static void ViewBands(void)
{
    Rect r;
    short L = kFrameL, R = kFrameR;
    short t0 = kStripH + gInset, b0 = Bottom(), bot = gWin->portRect.bottom;
    short yo = t0 + 4, yb = b0 + 7;      /* the outer lines, top and bottom */
    SetRect(&r, 0, t0, gWin->portRect.right - 2, t0 + kBand); EraseRect(&r);
    SetRect(&r, 0, b0, gWin->portRect.right - 2, bot); EraseRect(&r);
    PenPat(&qd.gray);                    /* dimmed above and below the border */
    SetRect(&r, 0, t0, gWin->portRect.right - 2, yo); PaintRect(&r);
    SetRect(&r, 0, yb + 1, gWin->portRect.right - 2, bot); PaintRect(&r);
    PenNormal();
    Margins(yo, t0 + kBand, 0);          /* the sides, into the corners */
    Margins(b0, yb + 1, 0);
    SetRect(&r, L + 1, yo + 1, R, yo + 3); EraseRect(&r);       /* the corners' */
    SetRect(&r, L + 1, yb - 2, R, yb); EraseRect(&r);           /* gaps */
    SetRect(&r, L, yo, R + 1, yo + 1); PaintRect(&r);            /* outer */
    SetRect(&r, L + 3, yo + 3, R - 2, yo + 6); PaintRect(&r);    /* inner, thick */
    SetRect(&r, L + 3, yb - 5, R - 2, yb - 2); PaintRect(&r);
    SetRect(&r, L, yb, R + 1, yb + 1); PaintRect(&r);
}

/* An image alone on its line, ![alt](path), away from the cursor: a
   dotted box two rows tall with a small picture, the alt text and the
   file's name (DESIGN.md, Images). The cursor in it shows the Markdown. */
static void DrawImageLine(LineInfo *li, short y, short h)
{
    Rect r, g;
    long p = li->ps, e = li->pe, a0, a1, u0, u1;
    short x, n, gx, gy;
    char buf[80];
    while (p < e && TB_Char(p) != '[') p++;
    a0 = p + 1;
    for (a1 = a0; a1 < e && TB_Char(a1) != ']'; a1++) ;
    u0 = a1 + 2;
    for (u1 = u0; u1 < e && TB_Char(u1) != ')' && TB_Char(u1) != ' '; u1++) ;
    SetRect(&r, li->x0, y + 2, li->right, y + h - 2);
    PenPat(&qd.gray);
    FrameRect(&r);
    PenNormal();
    gx = r.left + 8;                     /* the picture: a frame, hills, a sun */
    gy = y + (h - 14) / 2;
    SetRect(&g, gx, gy, gx + 20, gy + 14);
    FrameRect(&g);
    MoveTo(gx + 2, gy + 11); LineTo(gx + 7, gy + 6); LineTo(gx + 11, gy + 10);
    LineTo(gx + 13, gy + 8); LineTo(gx + 17, gy + 11);
    SetRect(&g, gx + 12, gy + 3, gx + 16, gy + 7);
    FrameOval(&g);
    x = gx + 30;
    SetFont(0, true, false);             /* the alt text, or "Image" */
    for (n = 0, p = a0; p < a1 && n < 79; p++) buf[n++] = (char)TB_Char(p);
    if (n == 0) { const char *im = "Image"; for (n = 0; n < 5; n++) buf[n] = im[n]; }
    while (n > 0 && x + TextWidth(buf, 0, n) > r.right - 6) n--;
    MoveTo(x, y + 3 + Asc(0));
    DrawText(buf, 0, n);
    TextFont(kFontMonaco);               /* the file, as the link names it */
    TextSize(9);
    TextFace(0);
    for (n = 0, p = u0; p < u1 && n < 79; p++) {
        char c = (char)TB_Char(p);
        if (c == '%' && p + 2 < u1 && TB_Char(p + 1) == '2' && TB_Char(p + 2) == '0') { c = ' '; p += 2; }
        buf[n++] = c;
    }
    while (n > 0 && x + TextWidth(buf, 0, n) > r.right - 6) n--;
    MoveTo(x, y + 3 + LH(0) + 10);
    DrawText(buf, 0, n);
    if (HasSel() && SelStart() <= li->ps && SelEnd() >= li->pe) {
        InsetRect(&r, 1, 1);             /* all of it selected */
        InvertRect(&r);
    }
    SetFont(0, false, false);
}

static void DrawLine(long line, short y)
{
    Rect r, dst;
    LineInfo li;
    short h = LineH(line), base, x, runX, n = 0, w;
    short screenY = y;
    long p, a, b, next;
    unsigned char st, runSt = 0;
    char c;
    Boolean off = gOffOK && h <= gOffH;  /* a line too tall draws directly */

    RgnHandle saved = NULL;
    if (off) {                           /* compose offscreen at y = 0 */
        SetPort(&gOffPort);
        y = 0;
    } else if (screenY + h > Bottom()) { /* drawn directly: never past the */
        Rect lim;                        /* footer's top (its progress line) */
        saved = NewRgn();
        GetClip(saved);
        SetRect(&lim, 0, 0, gWin->portRect.right, Bottom());
        {   RgnHandle both = NewRgn();   /* (and inside any fence already set) */
            RectRgn(both, &lim);
            SectRgn(saved, both, both);
            SetClip(both);
            DisposeRgn(both);
        }
    }
    SetRect(&r, 0, y, gWin->portRect.right - 2, y + h);
    EraseRect(&r);
    if (gFramed) Margins(y, y + h, screenY - y);
    if (line >= LY_Count())
        goto done;

    GetLine(line, &li);
    if (LY_Image(line)) {                /* a placeholder: the app shows no images */
        DrawImageLine(&li, y, h);
        goto done;
    }
    base = y + Asc(li.level == kTableLevel ? 0 : li.level);   /* table rows: the body's */

    /* the heading prefix hangs in the margin while the cursor is here */
    if (li.active && li.s == li.ps && li.prefixEnd > li.ps) {
        n = (short)(li.prefixEnd - li.ps);
        if (n > kRunMax) n = kRunMax;
        TB_Copy(li.ps, n, gRun);
        DrawRun(li.level, MD_MARK, XOf(&li, li.ps), base, n);
        n = 0;
    }

    if (!li.active)
        DrawBlock(&li, y, h, base);

    x = runX = li.x0;
    for (p = li.s; p < li.e; p++) {
        st = StyleAt(&li, p);
        if (st & MD_HIDDEN)
            continue;
        st &= (MD_BOLD | MD_ITALIC | MD_CODE | MD_MARK | MD_STRIKE | MD_LINK);
        w = CW(li.level, st, TB_Char(p));
        if (x + w > li.right)
            break;                       /* trailing spaces hang past the edge */
        if (n > 0 && (st != runSt || n == kRunMax)) {
            DrawRun(li.level, runSt, runX, base, n);
            runX = x;
            n = 0;
        }
        c = (char)TB_Char(p);
        if (li.level == 6 && c >= 'a' && c <= 'z')
            c -= 'a' - 'A';              /* H6: small caps stand-in */
        gRun[n++] = c;
        runSt = st;
        x += w;
    }
    DrawRun(li.level, runSt, runX, base, n);

    if (li.level == kTableLevel) {       /* a table: its bars dimmed, so the
                                            words read first */
        short bw = CW(kTableLevel, 0, '|');
        PenPat(&qd.gray);
        PenMode(patBic);
        for (p = li.s; p < li.e; p++)
            if (TB_Char(p) == '|') {
                short bx = XOf(&li, p);
                SetRect(&r, bx, y, bx + bw, y + h);
                PaintRect(&r);
            }
        PenNormal();
    }

    if (gHi[0]) {                        /* find: a box round each match */
        long lim = li.e, len = TB_Len();
        for (p = li.s; p < lim; p++)
            if (MatchAt(p, gHi, len)) {
                long q = p + gHi[0] < li.e ? p + gHi[0] : li.e;
                short x1 = XOf(&li, p), x2 = XOf(&li, q);
                if (x2 > x1) {
                    SetRect(&r, x1 - 1, y, x2 + 1, y + h);
                    FrameRect(&r);
                }
                p += gHi[0] - 1;
            }
    }
    if (gViewing && gDiffN && ParaDiffers(li.ps)) {   /* differs from now */
        SetRect(&r, kLeft - 14, y, kLeft - 11, y + h);
        PaintRect(&r);
    }

    if (HasSel()) {                      /* reverse the selected part */
        next = (line + 1 < LY_Count()) ? LY_Start(line + 1) : TB_Len() + 1;
        a = SelStart() > li.s ? SelStart() : li.s;
        b = SelEnd() < next ? SelEnd() : next;
        if (a < b) {
            short x1 = XOf(&li, a);
            short x2 = (b >= next && line + 1 < LY_Count())
                       ? li.right                           /* past line end */
                       : XOf(&li, b);
            if (x2 > x1) {
                SetRect(&r, x1, y, x2, y + h);
                InvertRect(&r);
            }
        }
    }
done:
    if (off) {
        short vis = h;                   /* a line half under the footer: only
                                            the part above it, so the footer
                                            is never painted over */
        SetPort(gWin);
        if (screenY + vis > Bottom()) vis = Bottom() - screenY;
        if (vis > 0) {
            SetRect(&r, 0, 0, gWin->portRect.right - 2, vis);
            SetRect(&dst, 0, screenY, gWin->portRect.right - 2, screenY + vis);
            CopyBits(&gOffPort.portBits, &gWin->portBits, &r, &dst, srcCopy, NULL);
        }
    }
    if (saved) { SetClip(saved); DisposeRgn(saved); }
}

/* Draw lines [from, to) that are on screen. */
static Boolean gHold;                    /* the Library is up: draw nothing */

void Ed_Hold(Boolean hold) { gHold = hold; if (hold) gCaretOn = false; }
Boolean Ed_IsHeld(void) { return gHold; }

/* Scroll position (DESIGN.md, Layout): a 2-pixel hairline in the right
   edge's last 2 pixels, which lines never paint; only when the document
   is longer than the screen. The thumb is the part on screen, by lines.
   Redrawn only when it moves, so typing never flickers it. */
static Rect gThumb;                      /* last drawn; empty: none */
static long LastVisible(void);

static void DrawHairline(Boolean force)
{
    Rect track, thumb;
    long n = LY_Count(), last;
    short top = kTopPad, bottom = Bottom(), h = bottom - top;
    if (gHold) return;
    SetRect(&track, gWin->portRect.right - 2, top, gWin->portRect.right, bottom);
    SetRect(&thumb, 0, 0, 0, 0);
    last = LastVisible();
    if (n > 0 && (gTop > 0 || last < n - 1)) {   /* more than fits */
        thumb = track;
        thumb.top = top + (short)((long)h * gTop / n);
        thumb.bottom = top + (short)((long)h * (last + 1) / n);
        if (thumb.bottom < thumb.top + 6) thumb.bottom = thumb.top + 6;
        if (thumb.bottom > bottom) { thumb.bottom = bottom; thumb.top = bottom - 6; }
    }
    if (!force && EqualRect(&thumb, &gThumb)) return;
    EraseRect(&track);
    if (!EmptyRect(&thumb)) PaintRect(&thumb);
    gThumb = thumb;
}

static void DrawLines(long from, long to)
{
    short y, bottom = Bottom();
    Rect r;
    if (gHold) return;
    if (from < gTop) from = gTop;
    y = LineTop(from);
    for (; from < to && y < bottom; from++) {
        DrawLine(from, y);
        y += LineH(from);
    }
    if (from >= LY_Count() && y < bottom) {  /* clear below the last line */
        SetRect(&r, 0, y, gWin->portRect.right - 2, Bottom());
        EraseRect(&r);
        if (gFramed) Margins(y, Bottom(), 0);
    }
    DrawHairline(false);
}

#define kToEnd 0x7FFFFFFFL

void Ed_DrawAll(void)
{
    Rect r;
    short top;
    gCaretOn = false;
    if (gHold) return;
    SetPort(gWin);
    top = kStripH + (gTopPad - kTopPadBase);   /* below the find bar, if open */
    if (!gOffOK) {                       /* no offscreen strip: blank, then draw */
        SetRect(&r, 0, top, gWin->portRect.right, Bottom());
        EraseRect(&r);
    } else {
        /* each line replaces itself in one CopyBits, full width but the last
           2 pixels: erase only what no line covers, so the page never goes
           blank first (opening and closing the drawer, the Library) */
        SetRect(&r, 0, top, gWin->portRect.right, LineTop(gTop));
        EraseRect(&r);
        if (gFramed) Margins(top, LineTop(gTop), 0);
        SetRect(&r, gWin->portRect.right - 2, kStripH, gWin->portRect.right,
                Bottom());
        EraseRect(&r);
    }
    if (!Chrome_FooterShown()) {         /* the strip above the footer's place */
        SetRect(&r, 0, Bottom(), gWin->portRect.right, gWin->portRect.bottom);
        EraseRect(&r);
    }
    SetRect(&gThumb, 0, 0, 0, 0);        /* its column was just cleared */
    if (ViewBand()) ViewBands();         /* a version: the frame's top and bottom */
    DrawLines(gTop, kToEnd);             /* (clears below the last line too) */
    ShowCaret();
}

/* last line that fits entirely on screen */
static long LastVisible(void)
{
    short y = kTopPad, bottom = Bottom();
    long i = gTop;
    while (i < LY_Count() - 1 && y + LineH(i) + LineH(i + 1) <= bottom) {
        y += LineH(i);
        i++;
    }
    return i;
}

static void CaretRect(Rect *r)
{
    LineInfo li;
    long line = LY_LineOf(gCaret);
    short x, y = LineTop(line);
    GetLine(line, &li);
    x = XOf(&li, gCaret);
    SetRect(r, x - 1, y, x, y + LineH(line));
}

static Boolean CaretVisible(void)
{
    long line = LY_LineOf(gCaret);
    return line >= gTop && line <= LastVisible();
}

static void ToggleCaret(void)
{
    Rect r;
    if (gHold || !CaretVisible()) { gCaretOn = false; return; }
    CaretRect(&r);
    InvertRect(&r);
    gCaretOn = !gCaretOn;
}

static void HideCaret(void)
{
    if (gCaretOn)
        ToggleCaret();
}

void Ed_HideCaret(void) { HideCaret(); }

static void ShowCaret(void)
{
    if (!gCaretOn && !HasSel() && gActive)
        ToggleCaret();
    gCaretTick = TickCount();
}

/* Scroll so the caret line is on screen; returns true if it redrew. */
static Boolean ScrollToCaret(void)
{
    long line = LY_LineOf(gCaret), old = gTop;
    if (line < gTop)
        gTop = line;
    else
        while (line > LastVisible() && gTop < line)
            gTop++;
    if (gTop != old) {
        Ed_DrawAll();
        return true;
    }
    return false;
}

/* Re-wrap the paragraph holding pos (an open marker may have started or
   ended there). Unchanged lines redraw in place, off screen: no shift. */
static void Rewrap(long pos)
{
    long first, oldCount, newCount;
    short was = LineKind(LY_LineOf(pos));
    if (!LY_Update(pos, 0, 0, &first, &oldCount, &newCount))
        return;
    if (oldCount == newCount && LineKind(LY_LineOf(pos)) == was)
        DrawLines(first, first + newCount);
    else
        DrawLines(first, kToEnd);
}

/* The cursor moved from oldPos: if it changed paragraph, the old one hides
   its Markdown markers and the new one shows them. */
static void Activate(long oldPos)
{
    LY_SetCaret(gCaret);
    if (MD_ParaStart(oldPos) == MD_ParaStart(gCaret)) {
        /* same paragraph: an unclosed marker the cursor crossed starts or
           stops styling what follows it */
        long a = oldPos < gCaret ? oldPos : gCaret, b = oldPos ^ gCaret ^ a, q;
        char c;
        for (q = a; q < b && q < TB_Len(); q++) {
            c = TB_Char(q);
            if (c == '*' || c == '_' || c == '`' || c == '~') {
                Rewrap(gCaret);
                break;
            }
        }
        return;
    }
    Rewrap(oldPos);                      /* an unclosed marker there ends */
    Rewrap(gCaret);
}

/* A Markdown marker the writer can't see (markers hidden): the cursor
   steps over it and delete never removes it by accident. Escapes are
   excluded; they move and delete as one character already. */
static Boolean Skippable(long pos)
{
    long ps, pe;
    short lvl;
    const unsigned char *sty;
    if (gShowMarks || pos < 0 || pos >= TB_Len()) return false;
    if (Enc_EscapeStart(pos) != pos) return false;
    ps = MD_ParaStart(pos);
    pe = MD_ParaEnd(pos);
    if (pos >= pe) return false;
    sty = MD_Parse(ps, pe, false, &lvl);
    return sty && (sty[pos - ps] & MD_HIDDEN);
}

/* End of the hidden heading prefix ("### ") that starts at p, or p. */
static long PrefixEnd(long p)
{
    long ps, pe, q;
    short lvl;
    const unsigned char *sty;
    if (gShowMarks || p >= TB_Len() || MD_ParaStart(p) != p) return p;
    ps = p;
    pe = MD_ParaEnd(p);
    sty = MD_Parse(ps, pe, false, &lvl);
    if (!sty) return p;
    for (q = p; q < pe && (sty[q - ps] & MD_PREFIX); q++)
        ;
    return q;
}

static long SkipLeft(long p)  { while (p > 0 && Skippable(p - 1)) p--; return p; }
static long SkipRight(long p) { while (p < TB_Len() && Skippable(p)) p++; return p; }

/* ---- selection --------------------------------------------------------- */

static void SetSel(long anchor, long caret)
{
    long oldS = SelStart(), oldE = SelEnd(), oldCaret = gCaret, lo, hi;
    long len = TB_Len();
    if (anchor < 0) anchor = 0;
    if (caret < 0) caret = 0;
    if (anchor > len) anchor = len;
    if (caret > len) caret = len;

    HideCaret();
    gAnchor = anchor;
    gCaret = caret;
    Activate(oldCaret);
    lo = oldS < SelStart() ? oldS : SelStart();
    hi = oldE > SelEnd() ? oldE : SelEnd();
    if (!ScrollToCaret())
        DrawLines(LY_LineOf(lo), LY_LineOf(hi) + 1);
    ShowCaret();
}

/* ---- editing ----------------------------------------------------------- */

/* The one primitive every change goes through. */
static Boolean Replace(long from, long oldLen, const char *src, long newLen,
                       long newCaret)
{
    long first, oldCount, newCount, oldCaret = gCaret;
    short oldLevel = LY_Count() > 0 ? LineKind(LY_LineOf(from)) : 0;

    HideCaret();
    if (oldLen > 0 || newLen > 0)        /* journal sees the change first */
        JR_Op(from, oldLen, src, newLen);
    if (!TB_Replace(from, oldLen, src, newLen)) {
        JR_Reset();                      /* keep the journal consistent */
        SysBeep(1);                      /* document full */
        return false;
    }
    MD_Invalidate();
    /* where the old cursor sits in the new text */
    if (oldCaret >= from + oldLen) oldCaret += newLen - oldLen;
    else if (oldCaret > from) oldCaret = from;

    gAnchor = gCaret = newCaret;
    LY_SetCaret(gCaret);
    if (!LY_Update(from, oldLen, newLen, &first, &oldCount, &newCount)) {
        SysBeep(1);
        LY_Rebuild();
        first = 0;
        oldCount = 0;
        newCount = 1;
    }
    if (!ScrollToCaret()) {
        if (oldCount == newCount && LineKind(LY_LineOf(from)) == oldLevel)
            DrawLines(first, first + newCount);
        else
            DrawLines(first, kToEnd);    /* lines below moved */
    }
    if (MD_ParaStart(oldCaret) != MD_ParaStart(gCaret))
        Rewrap(oldCaret);                /* its open marker, if any, ends */
    ShowCaret();
    return true;
}

static void Touch(long weight)
{
    Chrome_TextChanged();
    if (gWeight == 0)
        gFirstChange = TickCount();
    gWeight += weight;
    gLastEdit = TickCount();
}

long          Ed_ChangeWeight(void)    { return gWeight; }
unsigned long Ed_FirstChangeTick(void) { return gFirstChange; }
unsigned long Ed_LastEditTick(void)    { return gLastEdit; }
void          Ed_ClearChanges(void)    { gWeight = 0; }
long          Ed_Caret(void)           { return gCaret; }

/* A user edit: records undo, then replaces. */
static void Edit(long from, long oldLen, const char *src, long newLen,
                 Boolean typing)
{
    UndoRec r;
    Boolean coalesce = typing && gTyping && oldLen == 0 && gUndoN > 0
        && gUndo[gUndoN - 1].kind == 'i'
        && gUndo[gUndoN - 1].pos + gUndo[gUndoN - 1].len == from;
    if (gViewing) { SysBeep(1); return; }   /* a past version: read only */

    if (coalesce) {
        UndoRec *t = &gUndo[gUndoN - 1];
        if (t->len + newLen > t->cap) {
            long cap = t->cap * 2 + newLen;
            char *d = NewPtr(cap);
            if (d) {
                BlockMove(t->data, d, t->len);
                DisposePtr(t->data);
                t->data = d;
                t->cap = cap;
            } else
                coalesce = false;
        }
        if (coalesce) {
            BlockMove(src, t->data + t->len, newLen);
            t->len += newLen;
        }
    }
    if (!coalesce) {
        gGroup++;
        if (oldLen > 0 && MakeRec(&r, 'd', from, oldLen, 0))
            PushRec(gUndo, &gUndoN, &r);
        if (newLen > 0 && MakeRec(&r, 'i', from, newLen, src))
            PushRec(gUndo, &gUndoN, &r);
    }
    ClearRedo();
    gTyping = typing;
    gGoalX = -1;
    Touch(typing ? newLen : (oldLen + newLen < 50 ? 50 : oldLen + newLen));
    Replace(from, oldLen, src, newLen, from + newLen);
}

static void DeleteRange(long a, long b)
{
    a = Enc_EscapeStart(a);              /* escapes delete as one character */
    b = Enc_EscapeEnd(b);
    if (b > a)
        Edit(a, b - a, 0, 0, false);
}

/* After a delete: an empty pair left around the cursor (**|**, __|__,
   *|*, _|_, `|`) goes too, so the next word isn't styled by markers the
   writer can't see. Markers shown (Cmd-M): left alone, they're visible. */
static void CollapseEmptyPair(void)
{
    long c = gCaret, len = TB_Len();
    short k, i;
    char m;
    if (gShowMarks || HasSel() || c == 0) return;
    /* an opener left with nothing after it ("**|" at a line or word start,
       its text deleted) goes too */
    m = TB_Char(c - 1);
    if ((m == '*' || m == '_' || m == '`' || m == '~') && (c >= len || TB_Char(c) == '\r' || TB_Char(c) == ' ')) {
        long a = c;
        while (a > 0 && TB_Char(a - 1) == m && c - a < 3) a--;
        if (a == MD_ParaStart(c) || TB_Char(a - 1) == ' ') {
            DeleteRange(a, c);
            return;
        }
    }
    if (c >= len) return;
    m = TB_Char(c - 1);
    if (m != '*' && m != '_' && m != '`' && m != '~') return;
    for (k = (m == '`') ? 1 : 2; k >= (m == '~' ? 2 : 1); k--) {
        Boolean ok = c - k >= 0 && c + k <= len;
        for (i = 1; ok && i <= k; i++)
            ok = TB_Char(c - i) == m && TB_Char(c + i - 1) == m;
        if (ok && k == 1)                /* exactly one each side */
            ok = (c - 2 < 0 || TB_Char(c - 2) != m) && (c + 1 >= len || TB_Char(c + 1) != m);
        if (ok) {
            DeleteRange(c - k, c + k);
            return;
        }
    }
}

/* A hidden opener left alone at the cursor ("**|" at a line start or after
   a space, nothing after it) that the writer didn't just type: they can't
   see it, so it goes before typing there, rather than silently styling
   what comes next and showing up as "**" once the cursor leaves. */
static void DropLoneOpener(void)
{
    long c = gCaret, len = TB_Len(), a = c;
    char m;
    if (gShowMarks || HasSel() || c == 0) return;
    if (c < len && TB_Char(c) != '\r') return;      /* text after it */
    m = TB_Char(c - 1);
    if (m != '*' && m != '_' && m != '`' && m != '~') return;
    while (a > 0 && TB_Char(a - 1) == m && c - a < 3) a--;
    if (!(a == MD_ParaStart(c) || TB_Char(a - 1) == ' ')) return;
    if (!Skippable(a)) return;                       /* shown: it's plain text */
    if (gTyping && gUndoN > 0 && gUndo[gUndoN - 1].kind == 'i'
        && gUndo[gUndoN - 1].pos <= a
        && gUndo[gUndoN - 1].pos + gUndo[gUndoN - 1].len == c)
        return;                                      /* just typed: on purpose */
    DeleteRange(a, c);
}

static void InsertText(const char *s, long n, Boolean typing)
{
    Edit(SelStart(), SelEnd() - SelStart(), s, n, typing && !HasSel());
    if (typing)
        gTyping = true;                  /* later keystrokes join this undo */
}

void Ed_Undo(void)
{
    short g;
    UndoRec r;
    if (gUndoN == 0 || gViewing) { SysBeep(1); return; }
    g = gUndo[gUndoN - 1].group;
    while (gUndoN > 0 && gUndo[gUndoN - 1].group == g) {
        r = gUndo[--gUndoN];
        if (r.kind == 'i')
            Replace(r.pos, r.len, 0, 0, r.pos);
        else
            Replace(r.pos, 0, r.data, r.len, r.pos + r.len);
        PushRec(gRedo, &gRedoN, &r);
    }
    gTyping = false;
    Touch(50);
}

void Ed_Redo(void)
{
    short g;
    UndoRec r;
    if (gRedoN == 0 || gViewing) { SysBeep(1); return; }
    g = gRedo[gRedoN - 1].group;
    while (gRedoN > 0 && gRedo[gRedoN - 1].group == g) {
        r = gRedo[--gRedoN];
        if (r.kind == 'i')
            Replace(r.pos, 0, r.data, r.len, r.pos + r.len);
        else
            Replace(r.pos, r.len, 0, 0, r.pos);
        PushRec(gUndo, &gUndoN, &r);
    }
    gTyping = false;
    Touch(50);
}

/* ---- clipboard --------------------------------------------------------- */

/* The markers a style needs, in nesting order (outermost first). */
static short Markers(unsigned char st, char *out)
{
    short n = 0;
    if (st & MD_BOLD)   { out[n++] = '*'; out[n++] = '*'; }
    if (st & MD_ITALIC) out[n++] = '*';
    if (st & MD_STRIKE) { out[n++] = '~'; out[n++] = '~'; }
    if (st & MD_CODE)   out[n++] = '`';
    return n;
}

/* Style of the text at pos (0 if it's a marker or outside text). */
static unsigned char TextStyleAt(long pos)
{
    long ps, pe;
    short lvl;
    const unsigned char *sty;
    if (pos < 0 || pos >= TB_Len()) return 0;
    ps = MD_ParaStart(pos);
    pe = MD_ParaEnd(pos);
    if (pos >= pe) return 0;
    sty = MD_Parse(ps, pe, false, &lvl);
    if (!sty || (sty[pos - ps] & MD_MARK)) return 0;
    return sty[pos - ps] & (MD_BOLD | MD_ITALIC | MD_CODE | MD_STRIKE);
}

/* Copy keeps Markdown balanced: a selection that starts or ends inside a
   styled phrase gets the missing opening / closing markers added. */
void Ed_Copy(void)
{
    long a = SelStart(), b = SelEnd(), n = b - a, k;
    char pre[8], post[8];
    short np, nq, i;
    Ptr p;
    if (n <= 0) return;
    np = Markers(TextStyleAt(a), pre);
    nq = Markers(TextStyleAt(b - 1), post);
    for (i = 0; i < nq / 2; i++) {       /* close in reverse order */
        char t = post[i]; post[i] = post[nq - 1 - i]; post[nq - 1 - i] = t;
    }
    p = NewPtr(n + np + nq);
    if (!p) { SysBeep(1); return; }
    for (k = 0; k < np; k++) p[k] = pre[k];
    TB_Copy(a, n, p + np);
    for (k = 0; k < nq; k++) p[np + n + k] = post[k];
    ZeroScrap();
    PutScrap(n + np + nq, 'TEXT', p);
    DisposePtr(p);
}

/* Cmd-B / Cmd-I / Cmd-E: wrap the selection in marker m (k of them), or
   unwrap it if it's already wrapped; with no selection, put an empty pair
   at the cursor so what's typed next has the style. One undo step. */
void Ed_Format(char m, short k)
{
    long a = SelStart(), b = SelEnd(), len = TB_Len(), n, q;
    short i;
    Boolean wrapped;
    char *buf;
    if (a == b) {
        char pair[4];
        for (i = 0; i < 2 * k; i++) pair[i] = m;
        Edit(a, 0, pair, 2 * k, false);
        SetSel(a + k, a + k);
        return;
    }
    for (q = a; q < b; q++)
        if (TB_Char(q) == '\r') { SysBeep(1); return; }   /* one paragraph */
    while (a < b && TB_Char(a) == ' ') a++;      /* "** text**" isn't Markdown */
    while (b > a && TB_Char(b - 1) == ' ') b--;
    n = b - a;
    if (n == 0) return;
    wrapped = a >= k && b + k <= len;
    for (i = 1; wrapped && i <= k; i++)
        wrapped = TB_Char(a - i) == m && TB_Char(b + i - 1) == m;
    if (wrapped && k == 1)               /* "*x*", not the edge of "**x**" */
        wrapped = (a < 2 || TB_Char(a - 2) != m) && (b + 1 >= len || TB_Char(b + 1) != m);
    buf = NewPtr(n + 2 * k);
    if (!buf) { SysBeep(1); return; }
    if (wrapped) {
        TB_Copy(a, n, buf);
        Edit(a - k, n + 2 * k, buf, n, false);
        SetSel(a - k, b - k);
    } else {
        for (i = 0; i < k; i++) buf[i] = buf[k + n + i] = m;
        TB_Copy(a, n, buf + k);
        Edit(a, n, buf, n + 2 * k, false);
        SetSel(a + k, b + k);
    }
    DisposePtr(buf);
}

void Ed_Cut(void)
{
    if (!HasSel()) return;
    Ed_Copy();
    DeleteRange(SelStart(), SelEnd());
}

void Ed_Paste(void)
{
    Handle h = NewHandle(0);
    long offset, n;
    if (!h) return;
    n = GetScrap(h, 'TEXT', &offset);
    if (n > 0 && !gViewing) {
        HLock(h);
        InsertText(*h, n, false);
        Chrome_PastedText(*h, n);        /* already written: Stats skips them */
        HUnlock(h);
    }
    DisposeHandle(h);
}

void Ed_SelectAll(void)
{
    gTyping = false;
    SetSel(0, TB_Len());
}

/* ---- block prefixes: quotes, lists, headings --------------------------- */

typedef struct {
    long ps, pe;
    long quoteEnd;       /* after the "> > " part */
    long markStart;      /* the list marker, after its indent */
    long listEnd;        /* after the marker (and a task box) */
    long headEnd;        /* after a heading's "## " (== the text start) */
    short kind, quote, level;
    long number;         /* an ordered item's number */
    char bullet, delim;  /* the marker character: - * + or . ) */
} Parts;

static void GetParts(long ps, Parts *pt)
{
    long q, i;
    short lvl;
    const unsigned char *sty;
    pt->ps = ps;
    pt->pe = MD_ParaEnd(ps);
    sty = MD_Parse(ps, pt->pe, gShowMarks, &lvl);
    pt->kind = MD_KIND(MD_Block());
    pt->quote = MD_QUOTE(MD_Block());
    pt->level = lvl;
    pt->headEnd = ps;
    if (sty)
        while (pt->headEnd < pt->pe && (sty[pt->headEnd - ps] & MD_PREFIX))
            pt->headEnd++;
    q = ps;                              /* the parser's quote rule */
    for (i = 0; i < pt->quote; i++) {
        while (TB_Char(q) == ' ') q++;
        q++;                             /* the '>' */
        if (q < pt->pe && TB_Char(q) == ' ') q++;
    }
    pt->quoteEnd = q;
    pt->markStart = pt->listEnd = q;
    pt->number = 0;
    pt->bullet = '-';
    pt->delim = '.';
    if (pt->kind >= MD_BULLET && pt->kind <= MD_TASKDONE) {
        while (TB_Char(q) == ' ') q++;
        pt->markStart = q;
        if (pt->kind == MD_ORDERED) {
            while (TB_Char(q) >= '0' && TB_Char(q) <= '9')
                pt->number = pt->number * 10 + (TB_Char(q++) - '0');
            pt->delim = TB_Char(q);
        } else
            pt->bullet = TB_Char(q);
        q += 2;                          /* marker and its space */
        if (pt->kind == MD_TASK || pt->kind == MD_TASKDONE)
            q += (q + 3 < pt->pe) ? 4 : 3;
        if (q > pt->pe) q = pt->pe;
        pt->listEnd = q;
    }
    if (pt->kind == MD_CODELINE || pt->kind == MD_FENCE || pt->kind == MD_RULE)
        pt->headEnd = pt->listEnd = pt->markStart = pt->quoteEnd = ps;
}

static Boolean IsItem(short kind) { return kind >= MD_BULLET && kind <= MD_TASKDONE; }

/* Make an item's marker: "- ", "- [ ] ", "3. " */
static short MakeMarker(short kind, char bullet, long number, char delim, char *out)
{
    short n = 0;
    if (kind == MD_ORDERED) {
        char d[10];
        short k = 0;
        if (number < 1) number = 1;
        while (number > 0 && k < 9) { d[k++] = (char)('0' + number % 10); number /= 10; }
        while (k > 0) out[n++] = d[--k];
        out[n++] = delim;
        out[n++] = ' ';
    } else {
        out[n++] = bullet;
        out[n++] = ' ';
        if (kind == MD_TASK) { out[n++] = '['; out[n++] = ' '; out[n++] = ']'; out[n++] = ' '; }
    }
    return n;
}

/* Per-paragraph prefix change: replace [*from, *to) with out[0..n). */
typedef short (*PrefixFn)(Parts *pt, short index, long *from, long *to, char *out);

/* Apply fn to every paragraph touched by the selection, as one edit (one
   undo step). The selection keeps its place in the text. */
static void EditPrefixes(PrefixFn fn)
{
    long a = SelStart(), b = SelEnd(), first = MD_ParaStart(a), last, ps, total, n = 0;
    long newA = a, newB = b, shift = 0, paras = 1, q;
    short idx = 0, k;
    char pre[64], *buf;
    Parts pt;
    last = MD_ParaEnd(b > a && b > first && TB_Char(b - 1) == '\r' ? b - 1 : b);
    total = last - first;
    for (q = first; q < last; q++)
        if (TB_Char(q) == '\r') paras++;
    buf = NewPtr(total + paras * 64);
    if (!buf) { SysBeep(1); return; }
    for (ps = first; ps <= last; idx++) {
        long from = ps, to = ps;
        GetParts(ps, &pt);
        k = fn(&pt, idx, &from, &to, pre);
        for (q = ps; q < from; q++) buf[n++] = TB_Char(q);
        BlockMove(pre, buf + n, k);
        n += k;
        for (q = to; q < pt.pe; q++) buf[n++] = TB_Char(q);
        /* where the selection ends land */
        if (a >= ps && a <= pt.pe)
            newA = a < from ? a + shift : (a < to ? from + shift + k : a + shift + k - (to - from));
        if (b >= ps && b <= pt.pe)
            newB = b < from ? b + shift : (b < to ? from + shift + k : b + shift + k - (to - from));
        shift += k - (to - from);
        if (pt.pe >= last) break;
        buf[n++] = '\r';
        ps = pt.pe + 1;
    }
    if (shift != 0 || n != total) {
        Edit(first, total, buf, n, false);
        SetSel(newA, newB);
    }
    DisposePtr(buf);
}

static short gWant;                      /* the format being applied */
static Boolean gAllHave;                 /* every paragraph has it already */

/* Width of an item's marker and its space: 2 for "- ", 3 for "1. " */
static long MarkerW(Parts *pt)
{
    long q = pt->markStart;
    if (pt->kind != MD_ORDERED) return 2;
    while (TB_Char(q) >= '0' && TB_Char(q) <= '9') q++;
    return q + 2 - pt->markStart;
}

/* Nesting follows standard Markdown: a nested item starts where its
   parent's text starts (2 spaces under "- ", 3 under "1. "). */
static short FnIndent(Parts *pt, short idx, long *from, long *to, char *out)
{
    long sp = pt->markStart - pt->quoteEnd, n = sp, ps;
    short i;
    Parts up;
    if (!IsItem(pt->kind)) return 0;
    for (ps = pt->ps; ps > 0; ) {        /* items above, nearest first */
        ps = MD_ParaStart(ps - 1);
        GetParts(ps, &up);
        if (!IsItem(up.kind) || up.quote != pt->quote) break;
        {
            long usp = up.markStart - up.quoteEnd;
            if (gWant > 0 && usp <= sp) {        /* become its child */
                if (usp + MarkerW(&up) > sp) n = usp + MarkerW(&up);
                break;
            }
            if (gWant < 0 && usp < sp) {         /* line up with it */
                n = usp;
                break;
            }
        }
    }
    if (gWant < 0 && n == sp) n = 0;
    if (gWant > 0 && sp / 2 >= 3) n = sp;        /* three levels deep at most */
    *from = pt->quoteEnd;
    *to = pt->markStart;
    for (i = 0; i < n && i < 60; i++) out[i] = ' ';
    return i;
}

static short gCount;                     /* items numbered so far */

static short FnList(Parts *pt, short idx, long *from, long *to, char *out)
{
    if (pt->pe == pt->ps || pt->kind == MD_CODELINE || pt->kind == MD_FENCE) return 0;
    *from = pt->markStart;
    *to = pt->listEnd;
    if (gAllHave) {                      /* toggle off, indent and all */
        *from = pt->quoteEnd;
        return 0;
    }
    return MakeMarker(gWant, IsItem(pt->kind) && pt->kind != MD_ORDERED ? pt->bullet : '-',
                      ++gCount, '.', out);
}

static short FnQuote(Parts *pt, short idx, long *from, long *to, char *out)
{
    if (pt->kind == MD_CODELINE || pt->kind == MD_FENCE) return 0;
    *from = *to = pt->ps;
    if (gAllHave && pt->quote > 0) {     /* take one level off */
        long q = pt->ps;
        while (TB_Char(q) == ' ') q++;
        q++;
        if (q < pt->pe && TB_Char(q) == ' ') q++;
        *to = q;
        return 0;
    }
    if (gAllHave || pt->pe == pt->ps || pt->quote > 0) return 0;
    out[0] = '>';
    out[1] = ' ';
    return 2;
}

static short FnHeading(Parts *pt, short idx, long *from, long *to, char *out)
{
    short i, n = gAllHave ? 0 : gWant;
    if (pt->pe == pt->ps || pt->kind == MD_CODELINE || pt->kind == MD_FENCE || pt->kind == MD_RULE)
        return 0;
    *from = pt->listEnd;
    *to = pt->headEnd;
    for (i = 0; i < n; i++) out[i] = '#';
    if (n > 0) out[i++] = ' ';
    return i;
}

/* Does every non-empty paragraph in the selection already have it? */
static Boolean AllHave(short what)
{
    long a = SelStart(), b = SelEnd(), ps = MD_ParaStart(a);
    Parts pt;
    Boolean any = false;
    for (;;) {
        GetParts(ps, &pt);
        if (pt.pe > pt.ps) {
            Boolean has = what == 'q' ? pt.quote > 0
                        : what >= 1 && what <= 6 ? pt.level == what && pt.headEnd > pt.listEnd
                        : what == 0 ? true
                        : what == 'b' ? pt.kind == MD_BULLET
                        : what == 'n' ? pt.kind == MD_ORDERED
                        : pt.kind == MD_TASK || pt.kind == MD_TASKDONE;
            if (!has) return false;
            any = true;
        }
        if (pt.pe >= b || pt.pe >= TB_Len()) break;
        ps = pt.pe + 1;
    }
    return any;
}

/* Paragraph formats (Cmd-Shift-8/7/9/', Cmd-Opt-0-6): on every paragraph
   the selection touches; applying one that all of them have removes it. */
void Ed_BlockFormat(short what)
{
    gTyping = false;
    if (what == 'q') {
        gAllHave = AllHave('q');
        EditPrefixes(FnQuote);
    } else if (what >= 0 && what <= 6) {
        gWant = what;
        gAllHave = what == 0 || AllHave(what);
        EditPrefixes(FnHeading);
    } else if (what == 'b' || what == 'n' || what == 't') {
        gWant = what == 'b' ? MD_BULLET : what == 'n' ? MD_ORDERED : MD_TASK;
        gAllHave = AllHave(what);
        gCount = 0;
        EditPrefixes(FnList);
    }
}

/* ---- tables -------------------------------------------------------------
   Simple tables only, as Bear keeps them: rows are lines that start with
   "|", cells are what lies between the bars, nothing inside is styled.
   Tab and Shift-Tab go from cell to cell (Tab past the last adds a row);
   Return adds a row, and Return on an empty row ends the table. */

static long RowEnd(long p)               /* the "\r" (or the end) of p's line */
{
    long len = TB_Len();
    while (p < len && TB_Char(p) != '\r') p++;
    return p;
}

/* p's line, if it is a table row: its start and end; false otherwise. */
static Boolean TableRow(long p, long *rs, long *re)
{
    long a, len = TB_Len();
    if (p < 0 || p > len) return false;
    a = MD_ParaStart(p);
    if (!LY_Table(LY_LineOf(a))) return false;
    *rs = a;
    *re = RowEnd(a);
    return true;
}

static Boolean IsBar(long q, long rs)    /* a cell's bar, not an escaped \| */
{
    return TB_Char(q) == '|' && (q == rs || TB_Char(q - 1) != '\\');
}

/* The delimiter row (| --- | :-: |): Tab passes over it. */
static Boolean IsDelimRow(long rs, long re)
{
    long q;
    Boolean dash = false;
    for (q = rs; q < re; q++) {
        unsigned char c = TB_Char(q);
        if (c == '-') dash = true;
        else if (c != '|' && c != ':' && c != ' ' && c != '\t') return false;
    }
    return dash;
}

/* How many cells the row has: bars less one when it ends with a bar. */
static short CellCount(long rs, long re)
{
    long q, last = re;
    short bars = 0;
    for (q = rs; q < re; q++)
        if (IsBar(q, rs)) bars++;
    while (last > rs && (TB_Char(last - 1) == ' ' || TB_Char(last - 1) == '\t')) last--;
    if (last > rs && IsBar(last - 1, rs)) bars--;
    return bars < 1 ? 1 : bars;
}

/* Select cell k's words (or put the cursor inside it when it's empty). */
static Boolean SelectCell(long rs, long re, short k)
{
    long q, a = -1, b;
    short n = 0;
    for (q = rs; q < re; q++)
        if (IsBar(q, rs)) {
            if (n == k) { a = q + 1; break; }
            n++;
        }
    if (a < 0) return false;
    for (b = a; b < re && !IsBar(b, rs); b++)
        ;
    if (b == re && k > 0) {              /* past the last bar: no cell there */
        long t = a;
        while (t < re && (TB_Char(t) == ' ' || TB_Char(t) == '\t')) t++;
        if (t == re) return false;
    }
    q = a;
    while (q < b && TB_Char(q) == ' ') q++;
    while (b > q && TB_Char(b - 1) == ' ') b--;
    gTyping = false;
    gGoalX = -1;
    if (b > q) SetSel(q, b);
    else {
        q = a < re && TB_Char(a) == ' ' ? a + 1 : a;
        SetSel(q, q);
    }
    return true;
}

/* A body row: the delimiter row is somewhere above it in this table. */
static Boolean BelowDelim(long rs)
{
    long a, b;
    while (rs > 0 && TableRow(rs - 1, &a, &b)) {
        if (IsDelimRow(a, b)) return true;
        rs = a;
    }
    return false;
}

/* "|" typed as the first thing in an empty row (one Return or Tab just
   made): the writer is typing the row out by hand, so the empty cells go
   and the bar starts the row. True: done. */
static Boolean TableOwnRow(void)
{
    long rs, re, q;
    if (HasSel() || !TableRow(gCaret, &rs, &re) || gCaret != rs + 2) return false;
    for (q = rs; q < re; q++)
        if (TB_Char(q) != '|' && TB_Char(q) != ' ') return false;
    gTyping = false;
    Edit(rs, re - rs, "|", 1, false);
    SetSel(rs + 1, rs + 1);
    return true;
}

/* Which cell the cursor is in: bars before it, less the leading one. */
static short CellAt(long rs, long c)
{
    long q;
    short n = -1;
    for (q = rs; q < c; q++)
        if (IsBar(q, rs)) n++;
    return n;
}

/* An empty row for this table: "|   |   |" with the row's cell count. */
static short MakeRow(short cells, char *out)
{
    short n = 0, i;
    if (cells > 30) cells = 30;
    out[n++] = '|';
    for (i = 0; i < cells; i++) {
        out[n++] = ' '; out[n++] = ' '; out[n++] = ' '; out[n++] = '|';
    }
    return n;
}

/* Tab / Shift-Tab in a table row. False: not in one. */
static Boolean TableTab(short dir)
{
    long rs, re, c = SelStart();
    short k;
    if (!TableRow(c, &rs, &re)) return false;
    k = CellAt(rs, c);
    if (dir > 0) {
        if (k < 0) k = -1;
        if (SelectCell(rs, re, k + 1)) return true;
        while (re < TB_Len() && TableRow(re + 1, &rs, &re))
            if (!IsDelimRow(rs, re) && SelectCell(rs, re, 0)) return true;
        {   /* past the last cell of the last row: a new row */
            char row[130];
            long cur;
            short n, cells;
            TableRow(c, &rs, &re);
            cells = CellCount(rs, re);
            while (re < TB_Len() && TableRow(re + 1, &rs, &cur)) re = cur;
            row[0] = '\r';
            n = MakeRow(cells, row + 1) + 1;
            gTyping = false;
            Edit(re, 0, row, n, false);
            SetSel(re + 3, re + 3);
        }
        return true;
    }
    if (k > 0 && SelectCell(rs, re, k - 1)) return true;
    while (rs > 0 && TableRow(rs - 1, &rs, &re))
        if (!IsDelimRow(rs, re)) {
            k = CellCount(rs, re);
            while (k > 0 && !SelectCell(rs, re, k - 1)) k--;
            return true;
        }
    return true;                         /* the first cell: stay */
}

/* Return in a table row: a new row below, or out of the table from an
   empty one. False: not in a row, or before its first bar. */
static Boolean TableReturn(void)
{
    long rs, re, q, first;
    char row[130];
    short n;
    Boolean empty = true;
    if (HasSel() || !TableRow(gCaret, &rs, &re)) return false;
    for (first = rs; first < re && !IsBar(first, rs); first++)
        ;
    if (gCaret <= first) return false;   /* at the row's start: a plain Return */
    if (IsDelimRow(rs, re) || !BelowDelim(rs))
        return false;                    /* the header, or a table still being
                                            typed by hand: a plain Return */
    for (q = rs; q < re; q++)
        if (TB_Char(q) != '|' && TB_Char(q) != ' ' && TB_Char(q) != '\t')
            { empty = false; break; }
    gTyping = false;
    if (empty && !IsDelimRow(rs, re) && rs > 0 && TableRow(rs - 1, &q, &q)) {
        Edit(rs, re - rs, 0, 0, false);  /* an empty row: the table ends */
        SetSel(rs, rs);
        return true;
    }
    row[0] = '\r';
    n = MakeRow(CellCount(rs, re), row + 1) + 1;
    Edit(re, 0, row, n, false);
    SetSel(re + 3, re + 3);
    return true;
}

/* Insert Table: two columns, a header, its delimiter and one empty row,
   on lines of their own; the first header selected to type over. */
/* Replace [a, b) with n bytes of s as one undoable edit, the cursor kept
   where it was (moved along if the change is before it): links rewritten
   after a rename (relink.c). */
void Ed_ReplaceRange(long a, long b, const char *s, long n)
{
    long c = gCaret, an = gAnchor, d = n - (b - a);
    if (a < 0 || b < a || b > TB_Len()) return;
    gTyping = false;
    Edit(a, b - a, s, n, false);
    if (c >= b) c += d; else if (c > a) c = a + n;
    if (an >= b) an += d; else if (an > a) an = a + n;
    SetSel(an, c);
}

void Ed_InsertTable(void)
{
    static const char kT[] = "| Column | Column |\r| --- | --- |\r|   |   |";
    Ed_InsertOwnLines(kT, sizeof kT - 1, 2, 8);   /* "Column", to type over */
}

/* Text that stands on lines of its own (a table, an image): at the
   cursor's line if it's empty, else after it, with a blank line before
   and after when words are there; [selA, selB) of it selected after. */
void Ed_InsertOwnLines(const char *kT, short tn, short selA, short selB)
{
    char buf[300];
    short n = 0, i;
    long len = TB_Len(), at = HasSel() ? SelEnd() : gCaret, ls = MD_ParaStart(at), start;
    if (tn > 290) return;
    if (at > ls) {                       /* mid-line: after the line, a blank */
        at = RowEnd(at);                 /* line between */
        buf[n++] = '\r';
        buf[n++] = '\r';
    } else if (ls >= 2 && TB_Char(ls - 2) != '\r')
        buf[n++] = '\r';                 /* words just above: a blank line */
    start = at + n;
    for (i = 0; i < tn; i++) buf[n++] = kT[i];
    if (at < len && TB_Char(at) != '\r') {
        buf[n++] = '\r';                 /* words after it on this line: */
        buf[n++] = '\r';                 /* they follow a blank line */
    } else if (at + 1 < len && TB_Char(at + 1) != '\r')
        buf[n++] = '\r';                 /* words on the next line: a blank */
    gTyping = false;                     /* line, or they'd join the table */
    SetSel(at, at);
    Edit(at, 0, buf, n, false);
    SetSel(start + selA, start + selB);
}

/* Tab / Shift-Tab in a list: nest the item(s) a level deeper or shallower. */
static Boolean IndentItems(short dir)
{
    Parts pt;
    GetParts(MD_ParaStart(gCaret), &pt);
    if (!IsItem(pt.kind)) return false;
    gWant = dir;
    gTyping = false;
    EditPrefixes(FnIndent);
    return true;
}

/* Return in a list or quote: the next line continues it. On an empty item
   it ends the list instead (a nested one moves out a level). */
static Boolean ContinueBlock(void)
{
    Parts pt;
    char pre[80];
    short n = 0;
    long q;
    if (HasSel()) return false;
    GetParts(MD_ParaStart(gCaret), &pt);
    if (!IsItem(pt.kind) && pt.quote == 0) return false;
    if (gCaret < pt.headEnd) return false;
    if (pt.headEnd == pt.pe && gCaret == pt.pe) {   /* empty: end it */
        gTyping = false;
        if (IsItem(pt.kind) && pt.markStart > pt.quoteEnd) {
            gWant = -1;
            EditPrefixes(FnIndent);
        } else if (IsItem(pt.kind))
            DeleteRange(pt.quoteEnd, pt.pe);
        else {                           /* "> > ": drop the last level */
            q = pt.quoteEnd;
            while (q > pt.ps && TB_Char(q - 1) == ' ') q--;
            if (q > pt.ps) q--;
            DeleteRange(q, pt.pe);
        }
        return true;
    }
    pre[n++] = '\r';
    for (q = pt.ps; q < pt.markStart && n < 60; q++)
        pre[n++] = TB_Char(q);
    if (IsItem(pt.kind))
        n += MakeMarker(pt.kind == MD_TASKDONE ? MD_TASK : pt.kind, pt.bullet,
                        pt.number + 1, pt.delim, pre + n);
    InsertText(pre, n, false);
    return true;
}

/* Backspace at the start of a paragraph's text takes off its innermost
   format only: a heading's #s, else the list marker, else one quote level. */
static void DeleteInnerPrefix(long ps)
{
    Parts pt;
    long q;
    GetParts(ps, &pt);
    if (pt.headEnd > pt.listEnd)
        DeleteRange(pt.listEnd, pt.headEnd);
    else if (pt.listEnd > pt.markStart)
        DeleteRange(pt.markStart, pt.listEnd);
    else if (pt.quote > 0) {
        q = pt.quoteEnd;
        while (q > pt.ps && TB_Char(q - 1) == ' ') q--;
        if (q > pt.ps) q--;
        DeleteRange(q, pt.quoteEnd);
    } else
        DeleteRange(ps, PrefixEnd(ps));
}

/* A click on a task's box ticks or unticks it. */
static Boolean ClickTaskBox(long line, Point pt)
{
    LineInfo li;
    Parts p;
    long q;
    char c;
    if (gShowMarks || line < 0 || line >= LY_Count()) return false;
    GetLine(line, &li);
    if (li.s != li.ps || (MD_KIND(li.blk) != MD_TASK && MD_KIND(li.blk) != MD_TASKDONE))
        return false;
    if (pt.h < li.x0 - 22 || pt.h >= li.x0 - 2) return false;
    GetParts(li.ps, &p);
    for (q = p.markStart; q < p.listEnd && TB_Char(q) != '['; q++)
        ;
    if (q + 1 >= p.listEnd) return false;
    c = TB_Char(q + 1) == ' ' ? 'x' : ' ';
    {
        long a = gAnchor, k = gCaret;
        gTyping = false;
        Edit(q + 1, 1, &c, 1, false);
        SetSel(a, k);
    }
    return true;
}

/* ---- movement ---------------------------------------------------------- */

static Boolean IsWord(long pos)
{
    unsigned char c = TB_Char(pos);
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
        || (c >= '0' && c <= '9') || c >= 0x80 || c == '\'';
}

static long WordLeft(long p)
{
    while (p > 0 && !IsWord(p - 1)) p--;
    while (p > 0 && IsWord(p - 1)) p--;
    return p;
}

static long WordRight(long p)
{
    long len = TB_Len();
    while (p < len && !IsWord(p)) p++;
    while (p < len && IsWord(p)) p++;
    return p;
}

static long VerticalMove(long lines)
{
    LineInfo li;
    long line = LY_LineOf(gCaret), target;
    if (gGoalX < 0) {
        GetLine(line, &li);
        gGoalX = XOf(&li, gCaret);
    }
    target = line + lines;
    if (target < 0) return 0;
    if (target >= LY_Count()) return TB_Len();
    GetLine(target, &li);
    return PrefixEnd(PosAt(&li, gGoalX));
}

/* ---- smart typography (Settings; off by default: it changes the
   Markdown source) ---------------------------------------------------- */

static Boolean gSmart;

void    Ed_SetSmart(Boolean on) { gSmart = on; }
Boolean Ed_Smart(void) { return gSmart; }

/* In code (a ``` block, its fence, or a `span` open before the caret)
   characters stay as typed. */
static Boolean InCode(void)
{
    long ps = MD_ParaStart(gCaret), pe = MD_ParaEnd(gCaret), k, ticks = 0;
    short lvl;
    unsigned char b;
    MD_Parse(ps, pe, false, &lvl);
    b = MD_Block();
    if (MD_KIND(b) == MD_CODELINE || MD_KIND(b) == MD_FENCE) return true;
    for (k = ps; k < gCaret; k++) if (TB_Char(k) == '`') ticks++;
    return (ticks & 1) != 0;             /* inside an open `span` */
}

/* Typed ch, the smart way: curly quotes and apostrophes, -- to an em
   dash, ... to an ellipsis (MacRoman). True if it was handled. */
static Boolean Smarten(char ch)
{
    long ps = MD_ParaStart(gCaret);
    unsigned char prev = gCaret > ps ? TB_Char(gCaret - 1) : ' ';
    unsigned char prev2 = gCaret - 1 > ps ? TB_Char(gCaret - 2) : ' ';
    Boolean opening = prev == ' ' || prev == '\t' || prev == '(' || prev == '['
                   || prev == '\r' || gCaret == ps || prev == 0xD1 || prev == 0xD2
                   || prev == 0xD4;
    char c;
    if (ch != '"' && ch != '\'' && ch != '-' && ch != '.') return false;
    if (InCode()) return false;
    {   /* a table row (it starts with |) stays as typed: "--" in its
           separator row must stay hyphens, or it's no longer a table */
        long k = ps;
        while (k < gCaret && (TB_Char(k) == ' ' || TB_Char(k) == '\t')) k++;
        if (k < gCaret && TB_Char(k) == '|') return false;
    }
    switch (ch) {
    case '"':
        c = (char)(opening ? 0xD2 : 0xD3);           /* \u201C \u201D */
        InsertText(&c, 1, true);
        return true;
    case '\'':
        c = (char)(opening ? 0xD4 : 0xD5);           /* \u2018 \u2019 (apostrophe) */
        InsertText(&c, 1, true);
        return true;
    case '-':                            /* "--" to an em dash, but not at the
                                            line's start ("---" is a rule) */
        if (prev == '-' && prev2 != '-' && gCaret - 1 > ps) {
            InsertText(&ch, 1, true);    /* typed as typed, then the swap as its
                                            own step: Undo gives back "--" */
            c = (char)0xD1;
            gTyping = false;
            Edit(gCaret - 2, 2, &c, 1, false);
            return true;
        }
        return false;
    case '.':                            /* "..." to an ellipsis */
        if (prev == '.' && prev2 == '.' && gCaret - 2 >= ps) {
            InsertText(&ch, 1, true);    /* likewise: Undo gives back "..." */
            c = (char)0xC9;
            gTyping = false;
            Edit(gCaret - 3, 3, &c, 1, false);
            return true;
        }
        return false;
    }
    return false;
}

void Ed_Key(EventRecord *ev)
{
    unsigned char c = ev->message & charCodeMask;
    Boolean shift = (ev->modifiers & shiftKey) != 0;
    Boolean opt = (ev->modifiers & optionKey) != 0;
    Boolean cmd = (ev->modifiers & cmdKey) != 0;
    long line = LY_LineOf(gCaret), pos;
    Boolean vertical = false;
    Boolean wasBack = gBackRun;          /* the previous key was a Backspace */
    char ch;

    gBackRun = (c == 0x08 && !cmd && !opt);
    switch (c) {
    case 0x1C:                                           /* left */
        if (HasSel() && !shift) pos = SelStart();
        else if (cmd) pos = PrefixEnd(LY_Start(line));
        else if (opt) pos = WordLeft(gCaret);
        else {
            pos = SkipLeft(gCaret);
            if (pos > 0) pos = Enc_EscapeStart(pos - 1);
        }
        break;
    case 0x1D:                                           /* right */
        if (HasSel() && !shift) pos = SelEnd();
        else if (cmd) pos = LY_End(line);
        else if (opt) pos = WordRight(gCaret);
        else {
            pos = SkipRight(gCaret);
            if (pos < TB_Len()) pos = Enc_EscapeEnd(pos + 1);
        }
        break;
    case 0x1E:                                           /* up */
        pos = cmd ? 0 : VerticalMove(-1);
        vertical = true;
        break;
    case 0x1F:                                           /* down */
        pos = cmd ? TB_Len() : VerticalMove(1);
        vertical = true;
        break;
    case 0x01: pos = PrefixEnd(0); break;                /* home */
    case 0x04: pos = TB_Len(); break;                    /* end */
    case 0x0B: pos = VerticalMove(gTop - LastVisible()); vertical = true; break;  /* page up */
    case 0x0C: pos = VerticalMove(LastVisible() - gTop); vertical = true; break;  /* page down */

    case 0x08:                                           /* delete */
        if (HasSel()) DeleteRange(SelStart(), SelEnd());
        else if (cmd) DeleteRange(LY_Start(line), gCaret);
        else if (opt) DeleteRange(WordLeft(gCaret), gCaret);
        else if (SkipLeft(gCaret) < gCaret) {
            pos = SkipLeft(gCaret);
            if (PrefixEnd(pos) > pos)    /* "### " / "- " / "> " behind */
                DeleteInnerPrefix(pos);
            else if (wasBack             /* backspacing along: reopen the style */
                     || (gTyping && gUndoN > 0 && gUndo[gUndoN - 1].kind == 'i'
                      && gUndo[gUndoN - 1].pos <= pos
                      && gUndo[gUndoN - 1].pos + gUndo[gUndoN - 1].len == gCaret)
                     /* or an opener (line start / after a space): nothing of
                        it would be left to see */
                     || pos == MD_ParaStart(pos) || TB_Char(pos - 1) == ' ')
                DeleteRange(pos, SkipRight(gCaret));   /* a ** just typed goes as
                                               one unit: a misplaced close can be
                                               removed and retyped */
            else if (pos > 0)            /* otherwise markers stay put and the */
                DeleteRange(pos - 1, pos);   /* letter before them goes */
        } else if (gCaret > 0) {
            if (gTyping && gUndoN > 0 && gUndo[gUndoN - 1].kind == 'i'
                && gUndo[gUndoN - 1].len > 0
                && gUndo[gUndoN - 1].pos + gUndo[gUndoN - 1].len == gCaret) {
                /* backspacing over just-typed text: shrink the record */
                gUndo[gUndoN - 1].len--;
                Touch(1);
                Replace(gCaret - 1, 1, 0, 0, gCaret - 1);
            } else
                DeleteRange(gCaret - 1, gCaret);
            /* backspacing up to a hidden closing marker: it goes, so the
               style reopens and what's typed next continues it */
            pos = SkipLeft(gCaret);
            if (!gShowMarks && pos < gCaret && PrefixEnd(pos) == pos
                && pos > MD_ParaStart(pos) && TB_Char(pos - 1) != ' ')
                DeleteRange(pos, gCaret);
        }
        CollapseEmptyPair();
        return;
    case 0x7F:                                           /* forward delete */
        if (HasSel()) DeleteRange(SelStart(), SelEnd());
        else {
            pos = SkipRight(gCaret);
            if (pos < TB_Len() && TB_Char(pos) == '\r' && PrefixEnd(pos + 1) > pos + 1)
                DeleteRange(pos, PrefixEnd(pos + 1));   /* join; the heading's "### " goes too */
            else if (pos < TB_Len())         /* past hidden markers: the letter */
                DeleteRange(pos, pos + 1);
        }
        CollapseEmptyPair();
        return;
    case 0x0D: case 0x03:                                /* return, enter */
        DropLoneOpener();
        if (TableReturn())
            return;
        if (ContinueBlock())
            return;
        ch = '\r';
        InsertText(&ch, 1, true);
        return;
    case 0x09:                                           /* tab: 4 spaces */
        if (TableTab(shift ? -1 : 1))                    /* in a table: cells */
            return;
        if (IndentItems(shift ? -1 : 1))                 /* in a list: nest */
            return;
        if (!shift)
            InsertText("    ", 4, true);
        return;
    case 0x1B:                                           /* escape */
        return;
    default:
        if (c >= 0x20 && !cmd) {
            char two[2];
            long ps, k;
            DropLoneOpener();
            ps = MD_ParaStart(gCaret);
            ch = (char)c;
            /* "##text": Markdown needs a space after a heading's #s; put it in
               (2-6 #s only, so a "#hashtag" stays as typed) */
            if (!HasSel() && c != '#' && c != ' ' && gCaret - ps >= 2 && gCaret - ps <= 6) {
                for (k = ps; k < gCaret && TB_Char(k) == '#'; k++)
                    ;
                if (k == gCaret) {
                    two[0] = ' ';
                    two[1] = ch;
                    InsertText(two, 2, true);
                    return;
                }
            }
            if (c == '|' && TableOwnRow()) return;
            if (!HasSel() && gSmart && Smarten(ch)) return;
            InsertText(&ch, 1, true);
        }
        return;
    }

    /* movement */
    gTyping = false;
    if (!vertical)
        gGoalX = -1;
    pos = Enc_EscapeStart(pos);          /* never land inside an escape */
    if (shift)
        SetSel(gAnchor, pos);
    else
        SetSel(pos, pos);
}

/* ---- mouse ------------------------------------------------------------- */

static long LineAt(Point pt)
{
    long line = gTop;
    short y = kTopPad;
    if (pt.v < kTopPad) return gTop - 1;
    while (line < LY_Count() - 1 && y + LineH(line) <= pt.v) {
        y += LineH(line);
        line++;
    }
    return line;
}

static long HitTest(Point pt)
{
    LineInfo li;
    long line = gTop;
    short y = kTopPad;
    if (pt.v < kTopPad)
        line = gTop - 1;
    else
        while (line < LY_Count() - 1 && y + LineH(line) <= pt.v) {
            y += LineH(line);
            line++;
        }
    if (line < 0) return 0;
    if (line >= LY_Count()) return TB_Len();
    GetLine(line, &li);
    return PrefixEnd(PosAt(&li, pt.h));
}

long Ed_PosAt(Point pt) { return HitTest(pt); }

#define kHoldTicks 30                    /* half a second */
static Boolean gPressHeld;

Boolean Ed_ClickWasHold(void) { return gPressHeld; }

void Ed_Click(Point pt, EventRecord *ev)
{
    Point start;
    long pos = HitTest(pt), wordA = 0, wordB = 0, p, a, b;
    Boolean word = false;

    gBackRun = false;
    unsigned long lastScroll = 0;
    short bottom = Bottom();

    gTyping = false;
    gGoalX = -1;
    if (!(ev->modifiers & shiftKey) && ClickTaskBox(LineAt(pt), pt)) {
        while (StillDown()) ;
        return;
    }
    if (ev->when - gLastClick < kDoubleTicks && pos == gLastClickPos) {
        word = true;                     /* double-click: select the word */
        wordA = (pos > 0 && IsWord(pos - 1)) ? WordLeft(pos) : pos;
        wordB = WordRight(wordA);
        SetSel(wordA, wordB);
    } else if (ev->modifiers & shiftKey)
        SetSel(gAnchor, pos);
    else
        SetSel(pos, pos);
    gLastClick = ev->when;
    gLastClickPos = pos;
    gPressHeld = false;
    start = pt;

    while (StillDown()) {
        GetMouse(&pt);
        if (!word && !HasSel() && !(ev->modifiers & shiftKey)) {
            short dh = pt.h - start.h, dv = pt.v - start.v;
            if (dh < -3 || dh > 3 || dv < -3 || dv > 3)
                start.h = -1000;         /* it moved: a drag, not a hold */
            else if (start.h != -1000 && TickCount() - ev->when >= kHoldTicks) {
                gPressHeld = true;       /* press and hold: Paste pill */
                gLastClick = 0;          /* the release isn't half a double-click */
                return;
            }
        }
        if ((pt.v < kTopPad || pt.v > bottom) && TickCount() - lastScroll > 4) {
            long old = gTop;             /* drag past an edge: autoscroll */
            if (pt.v < kTopPad && gTop > 0) gTop--;
            if (pt.v > bottom && LastVisible() < LY_Count() - 1) gTop++;
            if (gTop != old) Ed_DrawAll();
            lastScroll = TickCount();
        }
        p = HitTest(pt);
        if (word) {
            a = p < wordA ? WordLeft(p) : wordA;
            b = p > wordB ? WordRight(p) : wordB;
            if (p < wordA) { if (a != SelStart() || gCaret != a) SetSel(wordB, a); }
            else if (b != SelEnd()) SetSel(a, b);
        } else if (p != gCaret)
            SetSel(gAnchor, p);
    }
}

/* ---- setup ------------------------------------------------------------- */

void Ed_Activate(Boolean active)
{
    HideCaret();
    gActive = active;
    ShowCaret();
}

void Ed_Idle(void)
{
    if (!HasSel() && gActive && TickCount() - gCaretTick >= kBlinkTicks) {
        ToggleCaret();
        gCaretTick = TickCount();
    }
}

Boolean Ed_UsingFallbackFont(void) { return gFallbackFont; }

void Ed_SetShowMarks(Boolean on)
{
    if (on == gShowMarks) return;
    gShowMarks = on;
    LY_SetShowMarks(on);
    gLayoutGen++;
    MD_Invalidate();
    LY_Rebuild();
    if (gAnchor == gCaret) {             /* caret never rests inside a hidden "# " */
        gAnchor = gCaret = PrefixEnd(MD_ParaStart(gCaret)) > gCaret
                           ? PrefixEnd(MD_ParaStart(gCaret)) : gCaret;
        LY_SetCaret(gCaret);
    }
    if (!ScrollToCaret())
        Ed_DrawAll();
}

Boolean Ed_ShowMarks(void) { return gShowMarks; }

Boolean Ed_HasSelection(void) { return HasSel(); }

/* Rects of the selection on its first and last lines (window coords). */
void Ed_SelectionBounds(Rect *first, Rect *last)
{
    LineInfo li;
    long a = SelStart(), b = SelEnd(), la = LY_LineOf(a), lb = LY_LineOf(b);
    short ya, yb;
    if (la < gTop) la = gTop;
    if (lb > LastVisible()) lb = LastVisible();
    if (lb < la) lb = la;
    ya = LineTop(la);
    yb = LineTop(lb);
    GetLine(la, &li);
    SetRect(first, XOf(&li, a < li.s ? li.s : a), ya, li.right, ya + LineH(la));
    GetLine(lb, &li);
    SetRect(last, li.x0, yb, XOf(&li, b > li.e ? li.e : b), yb + LineH(lb));
    if (la == lb) first->right = last->right;
}

/* Headings: whether there are any, and moving to the next / previous. */
static long FindHeading(long from, short dir)
{
    long len = TB_Len(), p = MD_ParaStart(from), pe;
    short lvl;
    for (;;) {
        if (dir > 0) {
            p = MD_ParaEnd(p);
            if (p >= len) return -1;
            p++;
        } else {
            if (p == 0) return -1;
            p = MD_ParaStart(p - 1);
        }
        pe = MD_ParaEnd(p);
        MD_Parse(p, pe, gShowMarks, &lvl);
        if (lvl > 0 && pe > p) return p;
    }
}

Boolean Ed_HasHeadings(void)
{
    long i, n = LY_Count();
    for (i = 0; i < n; i++)              /* the layout knows each line's level */
        if (LY_Level(i) > 0) return true;
    return false;
}

void Ed_JumpSection(short dir)
{
    long p = FindHeading(gCaret, dir);
    if (p < 0) { SysBeep(1); return; }
    gTyping = false;
    Ed_SetCaret(p);
}

/* Select a..b (the Library's folder-aware New picks "Untitled Chapter"). */
void Ed_Select(long a, long b)
{
    long len = TB_Len();
    if (a < 0) a = 0;
    if (b > len) b = len;
    if (a > b) a = b;
    gTyping = false;
    SetSel(a, b);
}

/* The selection as positions in the text (start <= end). */
void Ed_SelRange(long *start, long *end)
{
    *start = SelStart();
    *end = SelEnd();
}

/* Remove the selection (undoable): what Move to Cuts leaves behind. */
void Ed_DeleteSelection(void)
{
    if (HasSel()) InsertText("", 0, false);
}

/* Footnotes, the editing half (ROADMAP: footnotes before tables). The
   standard form is a mark [^label] in the text and a note "[^label]: ..."
   as its own paragraph, usually at the end. How they look on screen is
   still to be designed; until then they show as the plain text they are. */

/* A footnote mark or note starting at p: "[^" label "]". Returns the end
   (just past "]") and the label's bounds, or -1. */
static long FootAt(long p, long len, long *ls, long *le)
{
    long q;
    if (p + 3 >= len || TB_Char(p) != '[' || TB_Char(p + 1) != '^') return -1;
    for (q = p + 2; q < len && q - p < 34; q++) {
        unsigned char c = TB_Char(q);
        if (c == ']') break;
        if (c == ' ' || c == '\r' || c == '[' || c == '^') return -1;
    }
    if (q >= len || TB_Char(q) != ']' || q == p + 2) return -1;
    *ls = p + 2;
    *le = q;
    return q + 1;
}

static Boolean IsNoteAt(long p, long len)  /* "[^x]:" at a paragraph start */
{
    long ls, le, e = FootAt(p, len, &ls, &le);
    return e > 0 && e < len && TB_Char(e) == ':' && MD_ParaStart(p) == p;
}

static Boolean SameLabel(long a, long b, long n)
{
    long i;
    for (i = 0; i < n; i++)
        if (TB_Char(a + i) != TB_Char(b + i)) return false;
    return true;
}

/* Insert Footnote: a mark [^n] at the caret (after a selection), n one
   past the highest number used, and its note "[^n]: " at the end, where
   the caret goes to write it. Jump to Footnote comes back. */
Boolean Ed_InsertFootnote(void)
{
    long len = TB_Len(), p, ls, le, at = SelEnd(), num = 0, v, q;
    char buf[48];
    short n = 0, k;
    char d[8];
    if (IsNoteAt(MD_ParaStart(at), len))
        return false;                    /* marks go in the text, not a note */
    for (p = 0; p + 3 < len; p++)
        if (FootAt(p, len, &ls, &le) > 0) {
            for (v = 0, q = ls; q < le && v < 100000L; q++) {
                unsigned char c = TB_Char(q);
                if (c < '0' || c > '9') { v = 0; break; }
                v = v * 10 + (c - '0');
            }
            if (v > num) num = v;
        }
    num++;
    k = 0;
    do { d[k++] = (char)('0' + num % 10); num /= 10; } while (num > 0);
    buf[n++] = '['; buf[n++] = '^';
    while (k > 0) buf[n++] = d[--k];
    buf[n++] = ']';
    SetSel(at, at);
    InsertText(buf, n, false);           /* the mark */
    len = TB_Len();
    {
        char note[56];
        short m = 0, i;
        if (len > 0 && TB_Char(len - 1) != '\r') note[m++] = '\r';
        /* a blank line before the first note; notes then follow each other */
        if (!(len > 1 && IsNoteAt(MD_ParaStart(len - 1), len)))
            note[m++] = '\r';
        for (i = 0; i < n; i++) note[m++] = buf[i];
        note[m++] = ':'; note[m++] = ' ';
        SetSel(len, len);
        InsertText(note, m, false);      /* the note, caret after it */
    }
    return true;
}

/* Jump to Footnote: from a mark to its note, or from a note (anywhere in
   its paragraph) back to its first mark. False: not on either. */
Boolean Ed_JumpFootnote(void)
{
    long len = TB_Len(), c = gCaret, p, ls, le, e, ps = MD_ParaStart(c), tls, tle, q;
    Boolean fromNote = IsNoteAt(ps, len);
    if (fromNote) {
        FootAt(ps, len, &tls, &tle);
    } else {
        for (p = c > 34 ? c - 34 : 0, tls = -1; p <= c && p < len; p++) {
            e = FootAt(p, len, &ls, &le);
            if (e > 0 && c >= p && c <= e) { tls = ls; tle = le; break; }
        }
        if (tls < 0) return false;
    }
    for (q = 0; q + 3 < len; q++) {
        e = FootAt(q, len, &ls, &le);
        if (e < 0 || le - ls != tle - tls || !SameLabel(ls, tls, le - ls)) continue;
        if (fromNote != IsNoteAt(q, len)) {
            gTyping = false;
            if (fromNote) SetSel(e, e);              /* just past the mark */
            else SetSel(e + 2 <= len ? e + 2 : e, e + 2 <= len ? e + 2 : e);  /* after "]: " */
            return true;
        }
    }
    return false;
}

/* TK placeholders (ROADMAP, from the Neo review): "TK" is publishing's
   mark for "to come", a fact or name to fill in later. A TK counts when it
   stands as a word of its own, in capitals. */
static Boolean IsLetter(unsigned char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')
        || c >= 0x80;                    /* accented letters in Mac Roman */
}

static Boolean TKAt(long p, long len)
{
    return p + 1 < len && TB_Char(p) == 'T' && TB_Char(p + 1) == 'K'
        && (p == 0 || !IsLetter(TB_Char(p - 1)))
        && (p + 2 >= len || !IsLetter(TB_Char(p + 2)));
}

/* ---- find, replace and viewing a version: the editor's side ----------- */

/* The find bar opens or closes: the page starts px lower, and while the
   bar is open the page is framed like a window (a modal dialog's border,
   dimmed outside it). */
void Ed_SetFrame(Boolean on, short px)
{
    if (gFramed == on && gInset == px) return;
    gFramed = on;
    gInset = px;
    gTopPad = kTopPadBase + px + ViewBand();
    ScrollToCaret();
    Ed_DrawAll();
}

/* The framed page's top moves (Help's header folds or unfolds): the page
   on screen slides by the difference in one ScrollRect, and only the lines
   that come into view at the bottom are drawn (Robert, 215: the fold took
   seconds, redrawing every line). */
void Ed_ShiftFrame(short px)
{
    short oldTop, newTop, dy;
    Rect r;
    RgnHandle rg;
    long line;
    short y;
    if (!gFramed || px == gInset || gHold) { Ed_SetFrame(true, px); return; }
    oldTop = kStripH + (gTopPad - kTopPadBase);
    gInset = px;
    gTopPad = kTopPadBase + px + ViewBand();
    newTop = kStripH + (gTopPad - kTopPadBase);
    dy = newTop - oldTop;
    SetPort(gWin);
    HideCaret();
    rg = NewRgn();
    SetRect(&r, 0, dy < 0 ? newTop : oldTop, gWin->portRect.right, Bottom());
    if (rg) { ScrollRect(&r, 0, dy, rg); DisposeRgn(rg); }
    if (dy < 0) {                        /* lines come into view at the bottom */
        for (line = gTop, y = LineTop(gTop); line < LY_Count() && y + LineH(line) <= Bottom() + dy; line++)
            y += LineH(line);
        DrawLines(line, kToEnd);
    }
    ShowCaret();
}

void Ed_SetTopInset(short px)            /* the page starts px lower (find bar) */
{
    gInset = px;
    if (gTopPad == kTopPadBase + px + ViewBand()) return;
    gTopPad = kTopPadBase + px + ViewBand();
    ScrollToCaret();
    Ed_DrawAll();
}

void Ed_SetMatchTK(Boolean on) { gMatchTK = on; }

void Ed_SetHighlight(const unsigned char *pat)
{
    short n = pat ? pat[0] : 0, i;
    Boolean same;
    if (n > 63) n = 63;
    same = gHi[0] == n;
    for (i = 1; i <= n; i++) { if (gHi[i] != pat[i]) same = false; gHi[i] = pat[i]; }
    gHi[0] = (unsigned char)n;
    if (!same) Ed_DrawAll();             /* only when the boxes change */
}

/* The next match from 'from' (dir 1) or before it (dir -1), wrapping;
   -1 if none. Case-blind for A-Z. */
long Ed_FindFrom(const unsigned char *pat, long from, short dir)
{
    long len = TB_Len(), p, i;
    if (!pat[0] || pat[0] > len) return -1;
    for (i = 0; i <= len; i++) {
        if (dir > 0) { p = from + i; if (p > len - pat[0]) p -= len - pat[0] + 1; }
        else { p = from - 1 - i; if (p < 0) p += len - pat[0] + 1; }
        if (p >= 0 && MatchAt(p, pat, len)) return p;
    }
    return -1;
}

/* How many matches, and how many start before 'at' (for "2 of 3"). */
long Ed_CountMatches(const unsigned char *pat, long at, long *before)
{
    long len = TB_Len(), p, n = 0;
    *before = 0;
    if (!pat[0]) return 0;
    for (p = 0; p + pat[0] <= len; p++)
        if (MatchAt(p, pat, len)) {
            if (p < at) (*before)++;
            n++;
            p += pat[0] - 1;
        }
    return n;
}

void Ed_ReplaceSelection(const unsigned char *s)
{
    InsertText((const char *)s + 1, s[0], false);
}

/* Every match, in one edit (one Undo takes it back, one redraw): the
   span from the first match to the last is rebuilt with the changes.
   Returns how many, or -1 if there wasn't memory for it. */
long Ed_ReplaceAll(const unsigned char *pat, const unsigned char *rep)
{
    long len = TB_Len(), first = -1, last = -1, p, n = 0, o = 0, size;
    Ptr buf;
    if (!pat[0] || gViewing) return 0;
    for (p = 0; p + pat[0] <= len; p++)
        if (MatchAt(p, pat, len)) {
            if (first < 0) first = p;
            last = p + pat[0];
            n++;
            p += pat[0] - 1;
        }
    if (!n) return 0;
    size = (last - first) + n * ((long)rep[0] - pat[0]);
    buf = NewPtr(size > 0 ? size : 1);
    if (!buf) return -1;
    for (p = first; p < last; ) {
        if (MatchAt(p, pat, len)) {
            BlockMove(rep + 1, buf + o, rep[0]);
            o += rep[0];
            p += pat[0];
        } else
            buf[o++] = (char)TB_Char(p++);
    }
    SetSel(first, last);
    Edit(first, last - first, buf, o, false);
    DisposePtr(buf);
    return n;
}

/* ---- a past version shown in place, read only (History) ---------------
   The live text is held aside, untouched, with its cursor, scroll and
   Undo; the version takes the buffer; ending puts the live text back as
   it was. Paragraphs of the version not found in the live text get a bar
   in the margin. Saving ends the view first (document.c). */

static unsigned long ParaHash(const char *t, long n)
{
    unsigned long h = 2166136261UL;
    long i;
    for (i = 0; i < n; i++) h = (h ^ (unsigned char)t[i]) * 16777619UL;
    return h;
}

static int CmpHash(const void *a, const void *b)
{
    unsigned long x = *(const unsigned long *)a, y = *(const unsigned long *)b;
    return x < y ? -1 : x > y;
}

static void HashLive(void)
{
    long i, s = 0, n = 1;
    for (i = 0; i < gLiveLen; i++) if (gLive[i] == '\r') n++;
    gLiveHash = (unsigned long *)NewPtr(n * sizeof(unsigned long));
    gLiveHashN = 0;
    if (!gLiveHash) return;
    for (i = 0; i <= gLiveLen; i++)
        if (i == gLiveLen || gLive[i] == '\r') {
            gLiveHash[gLiveHashN++] = ParaHash(gLive + s, i - s);
            s = i + 1;
        }
    qsort(gLiveHash, gLiveHashN, sizeof(unsigned long), CmpHash);
}

static Boolean gWantDiffs;

static void FindDiffs(void)              /* the viewed text, paragraph by paragraph */
{
    long len = TB_Len(), i, s = 0, n = 1, cap;
    char buf[512];
    if (gDiffPS) { DisposePtr((Ptr)gDiffPS); gDiffPS = 0; }
    gDiffN = 0;
    if (!gLiveHash || !gWantDiffs) return;
    for (i = 0; i < len; i++) if (TB_Char(i) == '\r') n++;
    cap = n;
    gDiffPS = (long *)NewPtr(cap * sizeof(long));
    if (!gDiffPS) return;
    for (i = 0; i <= len; i++)
        if (i == len || TB_Char(i) == '\r') {
            unsigned long h = 2166136261UL, key;
            long q = s;
            while (q < i) {              /* hash in pieces: no big copy */
                long k = i - q < (long)sizeof buf ? i - q : (long)sizeof buf, j;
                TB_Copy(q, k, buf);
                for (j = 0; j < k; j++) h = (h ^ (unsigned char)buf[j]) * 16777619UL;
                q += k;
            }
            key = h;
            if (i > s && !bsearch(&key, gLiveHash, gLiveHashN, sizeof(unsigned long), CmpHash)
                && gDiffN < cap)
                gDiffPS[gDiffN++] = s;   /* in order: ready for ParaDiffers */
            s = i + 1;
        }
}

static void ShowText(const char *t, long n, long top)
{
    unsigned long h = 5381;
    long i;
    for (i = 0; i < n; i++) h = h * 33 + (unsigned char)t[i];
    TB_Replace(0, TB_Len(), t, n);
    MD_Invalidate();
    gAnchor = gCaret = 0;
    LY_SetCaret(0);                      /* laid out with the cursor at the top */
    if (!(gViewLY && gViewLYGen == gLayoutGen && gViewLYLen == n && gViewLYHash == h
          && LY_Restore(gViewLY))) {     /* the same text as last time: its layout */
        LY_Rebuild();
        if (gViewLY) DisposePtr(gViewLY);
        gViewLY = LY_Save();
        gViewLYGen = gLayoutGen; gViewLYLen = n; gViewLYHash = h;
    }
    gTop = top < LY_Count() ? top : (LY_Count() > 0 ? LY_Count() - 1 : 0);
    FindDiffs();
    Ed_DrawAll();
}

Boolean Ed_Viewing(void) { return gViewing; }

/* Show text t (copied in) read only; the live text is kept. diffs: mark
   paragraphs not in the live text (a version: yes; Help: no). */
static void Repad(void)                  /* the bands come and go with a view */
{
    gTopPad = kTopPadBase + gInset + ViewBand();
}

Boolean Ed_ViewText(const char *t, long n, Boolean diffs)
{
    gWantDiffs = diffs;
    if (diffs && !gLiveHash && gViewing) HashLive();   /* Help, then a version */
    if (!gViewing) {
        gLiveLen = TB_Len();
        gLive = NewPtr(gLiveLen > 0 ? gLiveLen : 1);
        if (!gLive) return false;
        TB_Copy(0, gLiveLen, gLive);
        gLiveTop = gTop; gLiveA = gAnchor; gLiveC = gCaret;
        if (gLiveLY) DisposePtr(gLiveLY);
        gLiveLY = LY_Save();             /* put back as it is on the way out */
        gLiveLYGen = gLayoutGen;
        gViewing = true;
        if (diffs) HashLive();           /* a version: its changes marked */
    }
    Repad();
    HideCaret();
    ShowText(t, n, gTop);
    return true;
}

void Ed_ViewEnd(void)
{
    if (!gViewing) return;
    gViewing = false;
    Repad();
    TB_Replace(0, TB_Len(), gLive, gLiveLen);
    DisposePtr(gLive); gLive = 0;
    if (gLiveHash) { DisposePtr((Ptr)gLiveHash); gLiveHash = 0; }
    if (gDiffPS) { DisposePtr((Ptr)gDiffPS); gDiffPS = 0; }
    gDiffN = 0;
    MD_Invalidate();
    gAnchor = gLiveA; gCaret = gLiveC;
    LY_SetCaret(gLiveC);
    if (!(gLiveLY && gLiveLYGen == gLayoutGen && LY_Restore(gLiveLY)))
        LY_Rebuild();                    /* fonts changed meanwhile: wrap again */
    if (gLiveLY) { DisposePtr(gLiveLY); gLiveLY = 0; }
    LY_SetCaret(gCaret);
    gTop = gLiveTop;
    Ed_DrawAll();
}

long Ed_ViewDiffs(void) { return gDiffN; }

/* Does the text hold a TK (the drawer's dot)? */
Boolean Ed_HasTK(void)
{
    long len = TB_Len(), p;
    for (p = 0; p + 1 < len; p++)
        if (TKAt(p, len)) return true;
    return false;
}

/* Select the next TK after the selection, wrapping to the top. Returns
   how many there are (0: none) and which one is now picked (1-based). */
short Ed_NextTK(short *which)
{
    long len = TB_Len(), p, from = SelEnd(), hit = -1;
    short total = 0, at = 0;
    for (p = 0; p + 1 < len; p++)
        if (TKAt(p, len)) {
            total++;
            if (hit < 0 && p >= from) { hit = p; at = total; }
            if (total == 32767) break;
        }
    if (total == 0) return 0;
    if (hit < 0) {                       /* none below: wrap to the first */
        for (p = 0; !TKAt(p, len); p++)
            ;
        hit = p;
        at = 1;
    }
    gTyping = false;
    SetSel(hit, hit + 2);                /* typing replaces it */
    if (which) *which = at;
    return total;
}

/* Drop a TK at the caret (or over the selection), spaced as a word. */
void Ed_InsertTK(void)
{
    long a = SelStart(), e = SelEnd(), len = TB_Len();
    char buf[4];
    short n = 0;
    if (a > 0 && TB_Char(a - 1) != ' ' && TB_Char(a - 1) != '\r') buf[n++] = ' ';
    buf[n++] = 'T';
    buf[n++] = 'K';
    if (e < len && TB_Char(e) != ' ' && TB_Char(e) != '\r') buf[n++] = ' ';
    InsertText(buf, n, false);
}

void Ed_SetCaret(long pos)
{
    if (pos < 0) pos = 0;
    if (pos > TB_Len()) pos = TB_Len();
    pos = PrefixEnd(MD_ParaStart(pos)) > pos ? PrefixEnd(MD_ParaStart(pos)) : pos;
    SetSel(pos, pos);
}

Boolean Ed_SetText(const char *text, long len)
{
    if (!TB_Replace(0, TB_Len(), text, len))
        return false;
    Ed_AdoptText();
    return true;
}

/* The text buffer was filled directly (opening a file): start editing it
   as a fresh document, without a copy of it in between. */
void Ed_AdoptText(void)
{
    MD_Invalidate();
    gAnchor = gCaret = 0;
    LY_SetCaret(0);
    LY_Rebuild();
    while (gUndoN > 0) FreeRec(&gUndo[--gUndoN]);
    ClearRedo();
    gWeight = 0;
    gTyping = false;
    gTop = 0;
    gAnchor = gCaret = PrefixEnd(0);     /* start of the visible text, past "# " */
    LY_SetCaret(gCaret);
    Ed_DrawAll();
}

#define kStripMaxH 48                    /* offscreen strip height */

/* A size's metrics, the first time something needs them: a heading size
   no document uses never has its font loaded (each is a resource read from
   disk, slow from a floppy). */
static void Need(short level)
{
    FontInfo fi;
    GrafPtr port;
    if (gHave[level]) return;
    GetPort(&port);
    SetPort(gWin);
    SetFont(level, false, false);
    GetFontInfo(&fi);
    gAsc[level] = fi.ascent;
    gLH[level] = fi.ascent + fi.descent + fi.leading;
    gCW[level] = CharWidth('m');
    gHave[level] = true;
    SetPort(port);
}

static void Measure(void)
{
    short i;
    gLayoutGen++;                        /* kept layouts are for other fonts */
    for (i = 0; i < 8; i++)
        gHave[i] = false;                /* measured again as needed */
    Need(0);                             /* the body, which every page has */
    SetPort(gWin);
    SetFont(0, false, false);
    ForgetWidths();
}

/* The nearest size the font really has (RealFont: a bitmap, or TrueType). */
static short Snap(short font, short want)
{
    static const short kTry[] = { 9, 10, 12, 14, 16, 18, 20, 24 };
    short i, best = want, bestD = 999, d;
    for (i = 0; i < 8; i++)
        if (RealFont(font, kTry[i])) {
            d = kTry[i] > want ? kTry[i] - want : want - kTry[i];
            if (d < bestD) { bestD = d; best = kTry[i]; }
        }
    return best;
}

Boolean Ed_FontAvailable(short fontID)
{
    return fontID == 0 ? !gFallbackFont : RealFont(fontID, 12) || RealFont(fontID, 9)
                                           || RealFont(fontID, 10);
}

short Ed_FontID(void)   { return gFontID; }

/* The next body size this font really has, up (dir > 0) or down; wraps. */
short Ed_StepBodySize(short dir)
{
    static const short kBody[] = { 9, 10, 12, 14, 16, 18 };
    short f = gFontID != 0 ? gFontID : (gFallbackFont ? kFontMonaco : kFontMDW);
    short j, k, idx = 0;
    for (j = 0; j < 6; j++)
        if (kBody[j] <= gSize[0]) idx = j;          /* where we are now */
    for (k = 1; k < 6; k++) {
        j = (short)((idx + (dir > 0 ? k : 6 - k)) % 6);
        if (RealFont(f, kBody[j])) return kBody[j];
    }
    return gSize[0];
}

short Ed_BodySize(void) { return gSize[0]; }

/* One font and body size for everything. Heading ladder: H1 2x, H2 1.6x,
   H3 1.4x, H4/H5 1.2x, H6 1x, each snapped to a real size. */
void Ed_SetFontChoice(short fontID, short body)
{
    static const short kPct[7] = { 100, 200, 160, 140, 120, 120, 100 };
    short i, f;
    if (!Ed_FontAvailable(fontID)) fontID = 0;
    gFontID = fontID;
    f = fontID != 0 ? fontID : (gFallbackFont ? kFontMonaco : kFontMDW);
    for (i = 0; i < 7; i++)
        gSize[i] = Snap(f, (short)((long)body * kPct[i] / 100));
    if (gSize[1] > 24) gSize[1] = Snap(f, 24);
    gSize[7] = Snap(kFontMonaco, body);  /* table rows: Monaco near the body */
    SetPort(gWin);
    Measure();
    gOffOK = gOffBits.baseAddr != 0;     /* the offscreen strip is fixed-height */
#if defined(DIAG_NO_OFFSCREEN) || defined(DIAG_MINIMAL)
    gOffOK = false;
#endif
    MD_Invalidate();                     /* (a line taller than the strip
                                            draws directly) */
    LY_Init(kColumnW, CW);
    if (!ScrollToCaret())
        Ed_DrawAll();
}

Boolean Ed_Init(WindowPtr w)
{
    short i;

    gWin = w;
    SetPort(w);
    gFallbackFont = !RealFont(kFontMDW, kSize[0]);
#if defined(DIAG_NO_MDWFONT) || defined(DIAG_MINIMAL)
    gFallbackFont = true;
#endif
    Measure();

    {   /* offscreen line strip, tall enough for any font choice's lines */
        short maxH = kStripMaxH, rowBytes = ((w->portRect.right + 15) / 16) * 2;
        Rect b;
        gOffH = maxH;                    /* taller lines draw directly */
        gOffBits.baseAddr = NewPtr((long)rowBytes * maxH);
#if defined(DIAG_NO_OFFSCREEN) || defined(DIAG_MINIMAL)
        gOffBits.baseAddr = 0;
#endif
        if (gOffBits.baseAddr) {
            gOffBits.rowBytes = rowBytes;
            SetRect(&b, 0, 0, w->portRect.right, maxH);
            gOffBits.bounds = b;
            OpenPort(&gOffPort);
            SetPortBits(&gOffBits);
            PortSize(b.right, b.bottom);
            RectRgn(gOffPort.visRgn, &b);
            ClipRect(&b);
            gOffOK = true;
            SetPort(w);
        }
    }

    if (!TB_Init(kBufferSize))
        return false;
    return LY_Init(kColumnW, CW);
}
