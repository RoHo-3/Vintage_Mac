/* Export: see export.h. The converters walk the document paragraph by
   paragraph with the same parser the page uses, so what's exported is
   what the page shows. */
#include "export.h"
#include "textbuf.h"
#include "markdown.h"
#include "encoding.h"

#ifndef EXPORT_HOST_TEST
#include "document.h"
#include "files.h"
#include "chrome.h"
#include "relink.h"
#include <Files.h>
#include <StandardFile.h>
#include <Memory.h>
#endif

typedef struct { char *p; long n, cap; Boolean full; } Out;

static void Put(Out *o, const char *s, long n)
{
    if (o->full || o->n + n > o->cap) { o->full = true; return; }
    while (n-- > 0) o->p[o->n++] = *s++;
}
static void PutS(Out *o, const char *s) { long n = 0; while (s[n]) n++; Put(o, s, n); }
static void PutC(Out *o, char c) { Put(o, &c, 1); }

/* An escaped character (one this Mac's fonts lack): plain text and RTF
   are in the Mac character set, so it becomes a ? there. */
static long SkipEscape(long p, long e)
{
    while (p < e && TB_Char(p) != kEscEnd) p++;
    return p;                            /* at the kEscEnd */
}

/* The url after a link's text: [text](url) with p at the ']' */
static Boolean UrlAt(long p, long e, long *u0, long *u1)
{
    long q;
    if (p + 1 >= e || TB_Char(p) != ']' || TB_Char(p + 1) != '(') return false;
    for (q = p + 2; q < e && TB_Char(q) != ')' && TB_Char(q) != ' '; q++) ;
    if (q >= e || TB_Char(q) != ')') return false;
    *u0 = p + 2; *u1 = q;
    return true;
}

static Boolean IsWebUrl(long u0, long u1)
{
    long q;
    for (q = u0; q < u1; q++) {
        char c = (char)TB_Char(q);
        if (c == ':') return true;
        if (c == '/' || c == '#') return false;
    }
    return false;
}

/* ---- RTF bits ---------------------------------------------------------- */

static void RtfChar(Out *o, unsigned char c)
{
    static const char kHex[] = "0123456789abcdef";
    if (c == '\\' || c == '{' || c == '}') { PutC(o, '\\'); PutC(o, (char)c); }
    else if (c == '\t') PutS(o, "\\tab ");
    else if (c >= 0x80) { PutS(o, "\\'"); PutC(o, kHex[c >> 4]); PutC(o, kHex[c & 15]); }
    else PutC(o, (char)c);
}

static void Num(Out *o, long v)
{
    char d[12];
    short k = 0;
    if (v < 0) { PutC(o, '-'); v = -v; }
    do { d[k++] = (char)('0' + v % 10); v /= 10; } while (v > 0);
    while (k > 0) PutC(o, d[--k]);
}

/* ---- one paragraph --------------------------------------------------------- */

static void Para(Out *o, char fmt, long ps, long pe, const unsigned char *sty,
                 short level, unsigned char blk, Boolean table, Boolean image)
{
    short kind = MD_KIND(blk), quote = MD_QUOTE(blk), depth = MD_LISTDEPTH(blk), i;
    unsigned char on = 0, st;
    Boolean rtf = fmt == kExRTF, inLink = false;
    long p, u0, u1;
    static const short kRtfSize[7] = { 24, 40, 32, 28, 24, 24, 22 };   /* half points */

    if (kind == MD_FENCE) return;        /* ``` lines, setext underlines: gone */
    if (rtf) {
        PutS(o, "\\pard");
        if (quote || kind == MD_BULLET || kind == MD_ORDERED || kind == MD_TASK || kind == MD_TASKDONE) {
            long li = (long)quote * 720 + (kind != MD_PLAIN && kind != MD_RULE ? (long)(depth + 1) * 360 : 0);
            PutS(o, "\\li"); Num(o, li);
            if (kind != MD_PLAIN && kind != MD_RULE) PutS(o, "\\fi-360");
        }
        if (kind == MD_RULE) PutS(o, "\\qc");
        if (level > 0) { PutS(o, "\\sb240\\b\\fs"); Num(o, kRtfSize[level]); }
        if (kind == MD_CODELINE || table) PutS(o, "\\f1\\fs20");
        PutC(o, ' ');
    } else {
        for (i = 0; i < quote; i++) PutS(o, "    ");
        if (kind != MD_PLAIN && kind != MD_RULE && kind != MD_CODELINE)
            for (i = 0; i < depth; i++) PutS(o, "  ");
    }
    if (kind == MD_RULE) { PutS(o, rtf ? "* * *\\par\r" : "* * *\r"); return; }
    /* the list's own marker, which the page draws rather than shows */
    if (kind == MD_BULLET) PutS(o, rtf ? "\\bullet\\tab " : "\245 ");
    else if (kind == MD_TASK) PutS(o, rtf ? "[ ]\\tab " : "[ ] ");
    else if (kind == MD_TASKDONE) PutS(o, rtf ? "[x]\\tab " : "[x] ");
    else if (kind == MD_ORDERED) {
        for (p = ps; p < pe && (TB_Char(p) == ' ' || TB_Char(p) == '>'); p++) ;
        while (p < pe && TB_Char(p) >= '0' && TB_Char(p) <= '9') PutC(o, (char)TB_Char(p++));
        PutS(o, rtf ? ".\\tab " : ". ");
    }
    if (image) {                         /* no picture in a text file: its words */
        long a = ps, b;
        while (a < pe && TB_Char(a) != '[') a++;
        for (b = a + 1; b < pe && TB_Char(b) != ']'; b++) ;
        PutS(o, "[Image");
        if (b > a + 1) { PutS(o, ": "); for (p = a + 1; p < b; p++) { if (rtf) RtfChar(o, TB_Char(p)); else PutC(o, (char)TB_Char(p)); } }
        PutS(o, rtf ? "]\\par\r" : "]\r");
        return;
    }
    for (p = ps; p < pe; p++) {
        unsigned char c = TB_Char(p);
        st = sty ? sty[p - ps] : 0;
        if (inLink && c == ']' && UrlAt(p, pe, &u0, &u1)) {   /* a link's end */
            if (rtf && (on & MD_LINK)) { PutS(o, "\\ulnone "); on &= ~MD_LINK; }
            if (IsWebUrl(u0, u1)) {      /* a web address stays readable */
                PutS(o, " (");
                for (; u0 < u1; u0++) { if (rtf) RtfChar(o, TB_Char(u0)); else PutC(o, (char)TB_Char(u0)); }
                PutC(o, ')');
            }
            inLink = false;
            p = u1;
            continue;
        }
        if (st & MD_HIDDEN) continue;
        if (st & MD_LINK) inLink = true;
        if (rtf) {                       /* style changes */
            unsigned char want = st & (MD_BOLD | MD_ITALIC | MD_CODE | MD_STRIKE | MD_LINK);
            if (table || kind == MD_CODELINE) want = 0;
            if ((want ^ on) & MD_BOLD)   PutS(o, (want & MD_BOLD) ? "\\b " : (level ? "" : "\\b0 "));
            if ((want ^ on) & MD_ITALIC) PutS(o, (want & MD_ITALIC) ? "\\i " : "\\i0 ");
            if ((want ^ on) & MD_CODE)   PutS(o, (want & MD_CODE) ? "\\f1 " : "\\f0 ");
            if ((want ^ on) & MD_STRIKE) PutS(o, (want & MD_STRIKE) ? "\\strike " : "\\strike0 ");
            if ((want ^ on) & MD_LINK)   PutS(o, (want & MD_LINK) ? "\\ul " : "\\ulnone ");
            on = want;
        }
        if (c == kEscStart) { p = SkipEscape(p, pe); PutC(o, '?'); continue; }
        if (rtf) RtfChar(o, c); else PutC(o, (char)c);
    }
    if (rtf) {
        if (on & MD_LINK) PutS(o, "\\ulnone");
        PutS(o, "\\plain\\f0\\fs24\\par\r");
    } else
        PutC(o, '\r');
}

static void Walk(Out *o, char fmt)
{
    long len = TB_Len(), ps = 0, pe;
    short level;
    Boolean fence = false;
    MD_SetCaret(-1);                     /* every paragraph as the page shows it */
    MD_Invalidate();
    while (ps <= len) {
        const unsigned char *sty;
        unsigned char blk;
        pe = MD_ParaEnd(ps);
        MD_ForceFence(fence);
        sty = MD_Parse(ps, pe, false, &level);
        blk = MD_Block();
        fence = MD_FENCEOPEN(blk);
        if (pe > ps || ps < len)
            Para(o, fmt, ps, pe, sty, level, blk, MD_Table(), MD_Image());
        if (pe >= len) break;
        ps = pe + 1;
    }
    MD_ForceFence(-1);
    MD_Invalidate();
}

/* Fountain: the script's text as it is (UTF-8, LF), its "# Title" line
   made the title page that Fountain apps print (Title: …). */
static void Fountain(Out *o)
{
    long len = TB_Len(), p = 0, q, e;
    char *buf;
    while (p < len && TB_Char(p) == '\r') p++;
    if (p + 2 < len && TB_Char(p) == '#' && TB_Char(p + 1) == ' ') {
        for (e = p; e < len && TB_Char(e) != '\r'; e++) ;
        PutS(o, "Title: ");
        for (q = p + 2; q < e; q++) {    /* one character at a time, as UTF-8 */
            char c = (char)TB_Char(q), u[8];
            long m;
            if ((unsigned char)c == kEscStart) {
                long s = q;
                q = SkipEscape(q, e);
                m = 0;
                {   char tmp[16]; long k = 0;
                    for (; s <= q && k < 16; s++) tmp[k++] = (char)TB_Char(s);
                    m = Enc_EncodeText(tmp, k, u, 8);
                }
            } else
                m = Enc_EncodeText(&c, 1, u, 8);
            if (m > 0) Put(o, u, m);
        }
        p = e;
        while (p < len && TB_Char(p) == '\r') p++;
        {   /* "Author: …", "Draft date: …" lines right after: the title
               page too (as Import leaves them) */
            long b = p, k;
            Boolean keys = b < len;
            while (keys && b < len && TB_Char(b) != '\r') {
                for (k = b; k < len && k - b < 24 && (TB_Char(k) == ' '
                     || (TB_Char(k) | 32) >= 'a' && (TB_Char(k) | 32) <= 'z'); k++) ;
                if (k == b || k >= len || TB_Char(k) != ':') { keys = false; break; }
                while (b < len && TB_Char(b) != '\r') b++;
                if (b < len) b++;
            }
            if (keys && b > p) {
                PutC(o, '\n');
                for (k = p; k < b; k++) { char c = (char)TB_Char(k); if (c == '\r') c = '\n'; if ((unsigned char)c < 0x80) PutC(o, c); else { char u[4]; long m = Enc_EncodeText(&c, 1, u, 4); if (m > 0) Put(o, u, m); } }
                while (o->n > 0 && o->p[o->n - 1] == '\n') o->n--;
                p = b;
                while (p < len && TB_Char(p) == '\r') p++;
            }
        }
        PutS(o, "\n\n");
    }
    if (p >= len || o->full) return;
    buf = (char *)NewPtr(len - p);
    if (!buf) { o->full = true; return; }
    TB_Copy(p, len - p, buf);
    {   long m = Enc_EncodeText(buf, len - p, o->p + o->n, o->cap - o->n);
        if (m < 0) o->full = true; else o->n += m;
    }
    DisposePtr(buf);
    PutC(o, '\n');
}

long EX_Convert(char fmt, char *out, long cap)
{
    Out o;
    o.p = out; o.n = 0; o.cap = cap; o.full = false;
    if (fmt == kExFountain) Fountain(&o);
    else {
        if (fmt == kExRTF)
            PutS(&o, "{\\rtf1\\mac\\deff0{\\fonttbl{\\f0\\froman Times;}{\\f1\\fmodern Courier;}}"
                     "\\fs24\r");
        Walk(&o, fmt);
        if (fmt == kExRTF) PutS(&o, "}\r");
    }
    return o.full ? -1 : o.n;
}

#ifndef EXPORT_HOST_TEST

/* ---- on the Mac ------------------------------------------------------------- */

static void PCat(unsigned char *s, const char *t)
{
    while (*t && s[0] < 63) s[++s[0]] = (unsigned char)*t++;
}

/* The writing this document is in, as a project folder; false if none. */
static Boolean Writing(short *vol, long *proj)
{
    long dir;
    return Doc_Location(vol, &dir) && Files_ProjectOf(*vol, dir, proj);
}

Boolean Export_IsScript(void)
{
    short vol;
    long proj;
    unsigned char kind[64];
    if (!Writing(&vol, &proj) || !Files_Kind(vol, proj, kind)) return false;
    return kind[0] >= 6 && kind[1] == 'S' && kind[2] == 'c' && kind[3] == 'r'
        && kind[4] == 'i' && kind[5] == 'p' && kind[6] == 't';
}

/* Append a file's bytes (UTF-8 as saved), a blank line after. */
static Boolean AddFile(Out *o, short vol, long dir, const unsigned char *name)
{
    short wd, ref;
    long n;
    char *b;
    if (!Files_WDFor(vol, dir, &wd) || FSOpen(name, wd, &ref) != noErr) return false;
    GetEOF(ref, &n);
    if (n > 0 && o->n + n + 2 <= o->cap) {
        b = o->p + o->n;
        if (FSRead(ref, &n, b) == noErr) {
            if (n >= 3 && (unsigned char)b[0] == 0xEF && (unsigned char)b[1] == 0xBB
                && (unsigned char)b[2] == 0xBF) {   /* no BOM in the middle */
                BlockMoveData(b + 3, b, n - 3);
                n -= 3;
            }
            while (n > 0 && (b[n - 1] == '\n' || b[n - 1] == '\r')) n--;
            o->n += n;
            PutS(o, "\n\n");
        }
    } else if (n > 0)
        o->full = true;
    FSClose(ref);
    return true;
}

static Boolean IsMd(const unsigned char *n)
{
    return n[0] > 3 && n[n[0] - 2] == '.' && (n[n[0] - 1] | 32) == 'm' && (n[n[0]] | 32) == 'd';
}

static Boolean Same(const unsigned char *a, const unsigned char *b)
{
    short i;
    if (a[0] != b[0]) return false;
    for (i = 1; i <= a[0]; i++)
        if ((a[i] | 32) != (b[i] | 32)) return false;
    return true;
}

/* Every document under dir in the Library's order, folders to six deep;
   Cuts (passages taken out) and the title page (added first) skipped. */
static void AddFolder(Out *o, short vol, long dir, short depth, const unsigned char *skip)
{
    DirItem *items;
    short n, i;
    if (depth > 6) return;
    items = (DirItem *)NewPtr(sizeof(DirItem) * kMaxItems);
    if (!items) return;
    n = Files_List(vol, dir, items, kMaxItems);
    for (i = 0; i < n && !o->full; i++) {
        if (items[i].isFolder) { AddFolder(o, vol, items[i].dirID, depth + 1, NULL); continue; }
        if (!IsMd(items[i].name)) continue;
        if (Same(items[i].name, (const unsigned char *)"\pCuts.md")) continue;
        if (skip && Same(items[i].name, skip)) continue;
        AddFile(o, vol, dir, items[i].name);
    }
    DisposePtr((Ptr)items);
}

static long WholeWriting(char *out, long cap, unsigned char *name)
{
    Out o;
    short vol;
    long proj;
    unsigned char title[64];
    o.p = out; o.n = 0; o.cap = cap; o.full = false;
    if (!Writing(&vol, &proj) || !Files_FolderName(vol, proj, name)) return -1;
    BlockMoveData(name, title, name[0] + 1);
    PCat(title, ".md");
    AddFile(&o, vol, proj, title);       /* the title page first, if there's one */
    AddFolder(&o, vol, proj, 0, title);
    return o.full ? -1 : o.n;
}

Boolean Export_Run(char fmt)
{
    static const char *const kExt[] = { ".txt", ".md", ".rtf", ".fountain", ".md" };
    static const char kFmts[] = { kExPlain, kExMarkdown, kExRTF, kExFountain, kExWriting };
    unsigned char name[64];
    const unsigned char *doc = Doc_Name();
    short k, wd, ref;
    long cap, n;
    char *buf;
    SFReply reply;
    Point where;
    GrafPtr port;
    OSErr err;
    OSType creator;
    for (k = 0; k < 5 && kFmts[k] != fmt; k++) ;
    if (k == 5) return false;
    Relink_Flush();
    Doc_Suspend();                       /* saved first: the whole writing reads files */
    cap = fmt == kExWriting ? 500000L : TB_Len() * 4 + 4096;
    buf = (char *)NewPtr(cap);
    if (!buf) { SysBeep(1); return false; }
    name[0] = 0;
    if (fmt == kExWriting)
        n = WholeWriting(buf, cap, name);
    else if (fmt == kExMarkdown) {
        FileFormat f;
        f.lineEnding = kEndLF;           /* as today's apps expect */
        f.bom = false;
        n = Enc_Encode(buf, cap, &f);
    } else
        n = EX_Convert(fmt, buf, cap);
    if (n < 0) {
        DisposePtr(buf);
        Chrome_ShowMessage((const unsigned char *)(fmt == kExWriting
            ? "\pThis writing is too long to export as one file"
            : "\pNot enough memory to export"), 3);
        return false;
    }
    if (fmt != kExWriting) {             /* "Chapter 1.md": "Chapter 1.txt" */
        if (doc && doc[0]) {
            BlockMoveData(doc, name, doc[0] + 1);
            for (k = name[0]; k > 1 && name[k] != '.'; k--) ;
            if (k > 1) name[0] = (unsigned char)(k - 1);
        } else
            PCat(name, "Untitled");
    }
    if (name[0] > 31 - 9) name[0] = 31 - 9;   /* room for ".fountain" */
    PCat(name, kExt[fmt == kExPlain ? 0 : fmt == kExMarkdown ? 1 : fmt == kExRTF ? 2
                    : fmt == kExFountain ? 3 : 4]);
    if (Files_LibraryParentWD(&wd)) Files_SetDialogFolder(wd);   /* beside the Library */
    SetPt(&where, 104, 60);
    GetPort(&port);
    SFPutFile(where, (ConstStringPtr)"\pExport a copy as:", name, NULL, &reply);
    SetPort(port);
    if (!reply.good) { DisposePtr(buf); return false; }
    creator = fmt == kExRTF ? 'MSWD' : 'ttxt';   /* Word for RTF; else TeachText */
    err = Create(reply.fName, reply.vRefNum, creator, 'TEXT');
    if (err != noErr && err != dupFNErr) { DisposePtr(buf); SysBeep(1); return false; }
    err = FSOpen(reply.fName, reply.vRefNum, &ref);
    if (err == noErr) {
        SetEOF(ref, 0);
        err = FSWrite(ref, &n, buf);
        FSClose(ref);
        FlushVol(NULL, reply.vRefNum);
    }
    DisposePtr(buf);
    if (err != noErr) { SysBeep(1); return false; }
    Chrome_ShowMessage((const unsigned char *)"\pExported", 2);
    return true;
}
#endif
