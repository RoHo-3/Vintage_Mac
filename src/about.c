/*
 * About and Help.
 *
 * About (Cmd-K > About Mac MD Write..., or the drawer): a card over the
 * page with what the app is for and a QR code a phone can scan to reach
 * the project's Issues page, where problems and ideas are collected. Any
 * key or click closes it.
 *
 * A web link (Cmd-click, or Follow Link): this Mac can't open the modern
 * web, so a card of the same kind shows the address, written out and as a
 * QR code for a phone (Robert's choice over FrogFind, Nov 29). Every QR
 * code in the app is made here, on the Mac, by qr.c.
 *
 * Help (Cmd-?, Cmd-K > Help..., or the drawer): a read-only page shown in
 * place, like a past version (findbar.c), so it scrolls and can be
 * searched. It explains the Library, the writing screen and the drawer,
 * then lists every Cmd-K command with its shortcut and a line on what it
 * does. That list is made from the command table itself (commands.c, the
 * "help" field), so a new command appears in Help the day it's added.
 */
#include "celebrate.h"
#include "about.h"
#include "commands.h"
#include "ask.h"
#include "textbuf.h"
#include "editor.h"
#include "chrome.h"
#include "build_number.h"
#include <Quickdraw.h>
#include <Fonts.h>
#include <Memory.h>
#include <TextUtils.h>
#include <ToolUtils.h>
#include <string.h>

#include "qr.h"

#define STR2(x) #x
#define STR(x) STR2(x)

static WindowPtr gWin;
static Boolean   gOpen;
static Rect      gCard;

/* The placeholder text (Robert's draft, to be edited before release). */
static const char kAbout[] =
    "Playing to the strengths of vintage Macintosh computers Mac MD Write is "
    "built for creative people who want a distraction free writing "
    "experience but also live in the modern world. To report issues or give "
    "ideas please scan the QR code to your right.";

void About_Init(WindowPtr w) { gWin = w; }
Boolean About_IsOpen(void) { return gOpen; }

const char kIssuesURL[] = "https://github.com/RoHo-3/Vintage_Mac/issues";

/* Make the code for text, unless it's the one made last (masks and error
   correction take a moment on a 68000). Modules a side, or 0. */
static short Code(const char *text)
{
    static char last[256];
    static short size;
    if (size && !strcmp(text, last)) return size;
    size = QR_Make(text);
    strncpy(last, text, sizeof last - 1);
    last[sizeof last - 1] = 0;
    return size;
}

/* The QR code for text at (x, y), scale pixels a module, with its white
   border (four modules, as the standard asks). Painted once into a
   bitmap kept for that text and scale; after that one CopyBits (Help's
   header draws it every time it opens or unfolds). */
static void PaintCode(short n, short x, short y, short scale)
{
    Rect r;
    short i, j;
    SetRect(&r, x, y, x + (n + 8) * scale, y + (n + 8) * scale);
    EraseRect(&r);
    for (i = 0; i < n; i++)              /* a run of dark modules: one rect */
        for (j = 0; j < n; j++)
            if (QR_Dark(j, i)) {
                short k = j, px = x + (j + 4) * scale, py = y + (i + 4) * scale;
                while (k + 1 < n && QR_Dark(k + 1, i)) k++;
                SetRect(&r, px, py, px + (k - j + 1) * scale, py + scale);
                PaintRect(&r);
                j = k;
            }
}

void QR_Draw(const char *text, short x, short y, short scale)
{
    static BitMap bm;
    static char forText[256];
    static short forScale;
    static Boolean have;
    short n = Code(text), w;
    Rect dst;
    GrafPtr port;
    if (!n) return;
    w = (n + 8) * scale;
    if (!have || forScale != scale || strcmp(forText, text)) {
        GrafPort gp;                     /* paint it once, off screen */
        if (bm.baseAddr) { DisposePtr(bm.baseAddr); bm.baseAddr = 0; }
        have = false;
        bm.rowBytes = (short)(((w + 15) / 16) * 2);
        bm.baseAddr = NewPtr((long)bm.rowBytes * w);
        if (bm.baseAddr) {
            SetRect(&bm.bounds, 0, 0, w, w);
            GetPort(&port);
            OpenPort(&gp);
            SetPortBits(&bm);
            PortSize(w, w);
            RectRgn(gp.visRgn, &bm.bounds);
            ClipRect(&bm.bounds);
            PaintCode(n, 0, 0, scale);
            ClosePort(&gp);
            SetPort(port);
            strncpy(forText, text, sizeof forText - 1);
            forText[sizeof forText - 1] = 0;
            forScale = scale;
            have = true;
        }
    }
    if (!have) { PaintCode(n, x, y, scale); return; }   /* no memory: as before */
    SetRect(&dst, x, y, x + w, y + w);
    GetPort(&port);
    CopyBits(&bm, &port->portBits, &bm.bounds, &dst, srcCopy, NULL);
}

short QR_Width(const char *text, short scale)
{
    short n = Code(text);
    return n ? (n + 8) * scale : 0;
}

/* Draw text in a column, wrapped at spaces; returns the next baseline. */
short About_Wrap(const char *t, short x, short y, short width, short lineH)
{
    short n = (short)strlen(t), start = 0;
    while (start < n) {
        short end = start, lastSpace = -1, w = 0;
        while (end < n) {
            w += CharWidth(t[end]);
            if (w > width) break;
            if (t[end] == ' ') lastSpace = end;
            end++;
        }
        if (end < n && lastSpace > start) end = lastSpace;
        MoveTo(x, y);
        DrawText(t, start, end - start);
        y += lineH;
        start = end;
        while (start < n && t[start] == ' ') start++;
    }
    return y;
}

/* ---- a web link, shown for a phone --------------------------------------- */

static char gLink[256];                  /* the link card's address, or "" */

/* Text with no spaces (an address) in a column, broken wherever the
   width runs out; returns the next baseline. */
static short WrapHard(const char *t, short x, short y, short width, short lineH, short maxLines)
{
    short n = (short)strlen(t), start = 0, lines = 0;
    while (start < n && lines < maxLines) {
        short end = start, w = 0;
        while (end < n && w + CharWidth(t[end]) <= width) w += CharWidth(t[end++]);
        if (end == start) end++;
        MoveTo(x, y);
        DrawText(t, start, end - start);
        start = end;
        y += lineH;
        lines++;
    }
    return y;
}

static void DrawLinkCard(void)
{
    Rect sh;
    short qx, scale, n = Code(gLink);
    scale = n && (n + 8) * 3 <= 150 ? 3 : 2;
    SetRect(&gCard, 46, 60, 466, 60 + 180);
    sh = gCard;
    OffsetRect(&sh, 3, 3);
    PaintRect(&sh);
    EraseRect(&gCard);
    FrameRect(&gCard);
    qx = n ? gCard.right - 12 - (n + 8) * scale : gCard.right - 12;
    TextFont(3); TextSize(12); TextFace(bold);
    MoveTo(gCard.left + 14, gCard.top + 22);
    DrawString((const unsigned char *)"\pA web link");
    TextSize(10); TextFace(0);
    About_Wrap(n ? "This Mac can't open the modern web. Scan the code with your "
                   "phone, or type the address on another computer:"
                 : "This Mac can't open the modern web, and the address is too "
                   "long for a code. Type it on another computer:",
               gCard.left + 14, gCard.top + 42, qx - gCard.left - 26, 13);
    TextFont(4); TextSize(9);            /* the address, in Monaco */
    WrapHard(gLink, gCard.left + 14, gCard.top + 90, qx - gCard.left - 26, 11, 6);
    if (n) QR_Draw(gLink, qx, gCard.top + 12, scale);
    TextFont(3); TextSize(9);
    MoveTo(gCard.left + 14, gCard.bottom - 10);
    DrawString((const unsigned char *)"\pAny key or click returns to your writing");
}

/* A web link: its card (the same family as About; any key closes it). */
void About_OpenLink(const char *url)
{
    Cel_Stop();
    if (!gWin) return;
    strncpy(gLink, url, sizeof gLink - 1);
    gLink[sizeof gLink - 1] = 0;
    Ed_HideCaret();
    gOpen = true;
    About_Draw();
}

void About_Draw(void)
{
    Rect sh;
    unsigned char line[64];
    short y, qx;
    if (!gOpen) return;
    SetPort(gWin);
    if (gLink[0]) { DrawLinkCard(); return; }
    SetRect(&gCard, 56, 70, 456, 70 + 160);
    sh = gCard;
    OffsetRect(&sh, 3, 3);
    PaintRect(&sh);                      /* shadow */
    EraseRect(&gCard);
    FrameRect(&gCard);
    TextFont(3); TextSize(12); TextFace(bold);
    MoveTo(gCard.left + 14, gCard.top + 22);
    DrawString((const unsigned char *)"\pMac MD Write");
    TextSize(9); TextFace(0);
    {
        const char *v = "0.06 alpha, build " STR(BUILD_NUMBER);
        short k;
        line[0] = 0;
        for (k = 0; v[k] && k < 60; k++) line[++line[0]] = (unsigned char)v[k];
    }
    MoveTo(gCard.left + 14, gCard.top + 35);
    DrawString(line);
    qx = gCard.right - 12 - QR_Width(kIssuesURL, 3);
    TextSize(10);
    y = About_Wrap(kAbout, gCard.left + 14, gCard.top + 56, qx - gCard.left - 26, 13);
    (void)y;
    QR_Draw(kIssuesURL, qx, gCard.top + 14, 3);
    TextSize(9);
    MoveTo(gCard.left + 14, gCard.bottom - 10);
    DrawString((const unsigned char *)"\pAny key or click closes this");
    TextFace(0);
}

void About_Open(void)
{
    Cel_Stop();                          /* a card covers the page: no square */
    if (!gWin) return;
    gLink[0] = 0;                        /* About itself, not a link */
    Ed_HideCaret();
    gOpen = true;
    About_Draw();
}

void About_Close(void)
{
    Chrome_DisarmHover();                /* a click to close isn't a hover */
    if (!gOpen) return;
    gOpen = false;
    gLink[0] = 0;
    SetPort(gWin);
    InvalRect(&gWin->portRect);          /* the page comes back by update */
}

/* ---- Help: Markdown, made fresh each time it opens ----------------------- */

typedef struct { Ptr p; long n, cap; } Buf;

static void Put(Buf *b, const char *s)
{
    long k = (long)strlen(s);
    if (b->n + k > b->cap) return;       /* (sized generously below) */
    BlockMove(s, b->p + b->n, k);
    b->n += k;
}

static const char *const kGuide[] = {
    "# Help\r",
    "Mac MD Write has three places: the Library, the writing screen, and the "
    "writing screen's drawer. Every command is also in Cmd-K: press it and "
    "type a word for what you want. Esc leaves Help.\r",
    "Search (above) takes a question too: type \"how do I add a table\" and "
    "the best answer is selected; Return goes to the next best. Cmd-K "
    "understands questions the same way.\r",
    "## The Library (Cmd-O)\r",
    "- **Recent**, at the top: the documents you opened last. A document from "
    "a writing shows the writing's name under its own.\r",
    "- **My Writings**: each writing is a piece of work, one document or "
    "many (a book's chapters and notes). Newest first. Open one to see "
    "inside; the path at the top goes back up (or Cmd-Up).\r",
    "- **Templates**, at the bottom: Article, Book, Essay, Journal, Script and "
    "Short Story, each with a link to a guide on writing one well.\r",
    "- **New**: a new writing here, or a new document inside the one you're in.\r",
    "## Writing features\r",
    "- **Footnotes**: Cmd-K, Insert Footnote puts a numbered mark like [^1] "
    "where the cursor is and its note at the end of the document, ready to "
    "type. Jump to Footnote goes from a mark to its note and back.\r",
    "- **TK**: type TK (or Cmd-K, Insert TK) for anything to fill in later: "
    "a name, a date, a fact. Cmd-K, Next TK finds each one in turn; the "
    "drawer puts a dot by documents that still have some.\r",
    "- **Links**: [words](Other Document.md) links to another document; "
    "Cmd-click it to go there and Cmd-[ to come back. A web link shows its "
    "address and a QR code for your phone.\r",
    "- **Tables**: Cmd-K, Insert Table puts a two-column table at the cursor, "
    "its first header selected to type over. Tab goes to the next cell (past "
    "the last, a new row), Shift-Tab goes back; Return adds a row, Return on "
    "an empty row ends the table. Rows start with |; keep tables simple.\r",
    "- **Images**: Cmd-K, Insert Image, then pick the picture file: a link "
    "to it, ![description](path), goes on its own line with the description "
    "selected to type. This Mac doesn't load pictures, so the line shows as "
    "a box with the description and the file's name; the cursor in it shows "
    "the Markdown. Other apps show the picture.\r",
    "- **Export**: drawer > Export (or Cmd-K, export) saves a copy as plain "
    "text (marks taken out, for this Mac's apps), Markdown (for today's "
    "computers), RTF (styles kept, for Word) or, for a Script, Fountain. The "
    "whole writing can go out as one Markdown file. The writing doesn't "
    "change; the Save dialog opens beside the Library.\r",
    "- **Cuts**: Cmd-K, Move to Cuts takes the selection out and keeps it in "
    "Cuts.md beside the document, so nothing cut is lost.\r",
    "- **Focus**: in the drawer, set a goal in minutes or words (Custom... "
    "for your own). It starts when you start typing; the footer counts, and "
    "the goal ends with a bell and a celebration.\r",
    "- **Smart quotes and dashes** (Settings): curly quotes, -- for an em "
    "dash, ... for an ellipsis as you type. Undo gives back what you typed.\r",
    "- **History**: every version is kept. In the drawer's History, pick one "
    "to read it; Cmd-< and Cmd-> step through them, Esc comes back.\r",
    "## Your existing Markdown documents\r",
    "Import... at the top right of the Library copies a Markdown file (.md, "
    ".txt or .markdown) into My Writings as a new writing; the original "
    "stays where it was. To get files onto this Mac, a floppy, a shared disk "
    "or a SCSI card all work.\r",
    "## The writing screen\r",
    "- Just type. Markdown marks (# for headings, ** for bold) hide when the "
    "cursor leaves a paragraph; Cmd-M shows them everywhere.\r",
    "- Move the pointer to the top for the strip: the drawer button on the "
    "left, the document's name in the middle.\r",
    "- Pause and the footer appears: word count, session clock, and the save "
    "dot. A Focus goal sits in the middle.\r",
    "- Select text and a small pill offers formatting.\r",
    "- It saves on its own, and History keeps the versions.\r",
    "- A link to another document opens with a Cmd-click.\r",
    "## Keys and clicks on the page\r",
    "- **Moving**: the arrow keys; Option-Left and Option-Right a word; "
    "Cmd-Left and Cmd-Right the start and end of the line; Cmd-Up and "
    "Cmd-Down (or Home and End) the top and bottom; Page Up and Page Down "
    "a screen.\r",
    "- **Selecting**: hold Shift with any of those; drag with the mouse; "
    "Shift-click to extend; double-click a word; Cmd-A all.\r",
    "- **Deleting**: Delete the letter before, Option-Delete the word, "
    "Cmd-Delete back to the line's start; forward delete (Del) the letter "
    "after. Hidden Markdown marks are stepped over, never deleted by "
    "accident.\r",
    "- **Return and Tab**: Return carries on a list or quote, and on an "
    "empty item ends it; Tab nests a list item, Shift-Tab brings it back; "
    "in a table Tab and Shift-Tab go from cell to cell. Elsewhere Tab puts "
    "in four spaces.\r",
    "- **Clicks**: click a task's box to tick it; Cmd-click a link to "
    "follow it (Cmd-[ comes back); press and hold for Paste and Select All; "
    "move the pointer to the top for the strip.\r",
    "- **Find** (Cmd-F): Return or Cmd-G the next match, Shift-Return or "
    "Cmd-Shift-G the one before; Tab between Find and Replace; Esc closes.\r",
    "- **In the Library**: the arrow keys move, Return opens, typing a "
    "letter jumps to a name, Cmd-R renames, Cmd-D duplicates, Cmd-Delete "
    "moves to the Trash, Cmd-Up goes up a folder, Esc goes back to writing.\r",
    "## The drawer (Cmd-\\ , or the button at the top left)\r",
    "- Your writing's documents and folders, the open one in bold; a dot marks "
    "a document that still has a TK to fill in.\r",
    "- **Sections**, the headings; **Focus**, goals in minutes or words; "
    "**Find**; **History**, past versions to read in place; **Settings**.\r",
    "- **Library**, **Help**, **About** and **Quit** at the bottom.\r",
    "## Every command (Cmd-K)\r",
    0
};

/* "How do I…" in Help: the paragraphs of the Help text (in the text
   buffer while Help shows) that best answer the question, best first:
   up to max, as [starts, ends). A command's line is scored with its
   name and search words; a guide line ("- **Footnotes**: …") with its
   bold name; headings aren't answers. */
short Help_Answer(const unsigned char *q, long *starts, long *ends, short max)
{
    AskQuery a;
    short n, i, k, found = 0, sc[8];
    const Command *t = Cmd_Table(&n);
    long len = TB_Len(), p = 0, e;
    static char para[700], name[64];
    if (max > 8) max = 8;
    if (!q[0] || !Ask_Parse((const char *)q + 1, q[0], &a)) return 0;
    while (p < len) {
        short m = 0, s, nm = 0;
        const char *keys = NULL;
        for (e = p; e < len && TB_Char(e) != '\r'; e++)
            if (m < 699) para[m++] = (char)TB_Char(e);
        para[m] = 0;
        if (m > 0 && para[0] != '#') {
            name[0] = 0;
            if (m > 4 && para[0] == '-' && para[2] == '*' && para[3] == '*') {
                for (i = 4; i < m && nm < 63 && !(para[i] == '*' && para[i + 1] == '*'); i++)
                    name[nm++] = para[i];
                name[nm] = 0;
                for (i = 0; i < n; i++)
                    if (!strcmp(t[i].name, name)) { keys = t[i].keys; break; }
            }
            s = Ask_Score(&a, name, keys, para);
            if (s > 0) {                 /* keep the best max, best first */
                for (k = found; k > 0 && sc[k - 1] < s; k--)
                    if (k < max) { sc[k] = sc[k - 1]; starts[k] = starts[k - 1]; ends[k] = ends[k - 1]; }
                if (k < max) {
                    sc[k] = s; starts[k] = p; ends[k] = e;
                    if (found < max) found++;
                }
            }
        }
        p = e + 1;
    }
    return found;
}

Boolean Help_Build(Ptr *text, long *len)
{
    Buf b;
    short n, i, g;
    const Command *t = Cmd_Table(&n);
    static const char *const kGroups[] = { "Navigate", "Write", "Document", "View", "App", 0 };
    b.cap = 24000;                       /* about 12K today */
    b.p = NewPtr(b.cap);
    b.n = 0;
    if (!b.p) return false;
    for (i = 0; kGuide[i]; i++) Put(&b, kGuide[i]);
    for (g = 0; kGroups[g]; g++) {
        Put(&b, "### ");
        Put(&b, kGroups[g]);
        Put(&b, "\r");
        for (i = 0; i < n; i++) {
            if (strcmp(t[i].group, kGroups[g]) != 0) continue;
            Put(&b, "- **");
            Put(&b, t[i].name);
            Put(&b, "**");
            if (t[i].shortcut[0]) {      /* in backticks: Cmd-\ stays as typed */
                Put(&b, " `");
                Put(&b, t[i].shortcut);
                Put(&b, "`");
            }
            Put(&b, ": ");
            Put(&b, t[i].help);
            Put(&b, "\r");
        }
    }
    Put(&b, "## Telling us what you think\r");
    Put(&b, "Problems and ideas are collected on the project's Issues page: "
            "scan the QR code above with a phone, or type "
            "github.com/RoHo-3/Vintage_Mac/issues on another computer. "
            "A web link in your writing works the same way: Cmd-click it "
            "for its address and a code for your phone.\r");
    *text = b.p;
    *len = b.n;
    return true;
}
