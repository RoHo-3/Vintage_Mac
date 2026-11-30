/*
 * The find bar, and viewing a past version in place (DESIGN.md: Find;
 * History). Both use the same two-row bar across the top of the page; the
 * page moves down by its height while it is open, so nothing is covered.
 *
 * Find (Cmd-F):      Find [........]  2 of 3  < >              Esc closes
 *                    Replace [.....]  (Replace) (Replace All)
 * Viewing a version: an inverted strip naming the version and the keys,
 *                    then Find [........]  2 of 3  < >  (no Replace).
 *
 * Both rows are always there: choosing Replace moves nothing. Return or
 * Cmd-G finds the next match, Shift-Return or Cmd-Shift-G the previous,
 * Tab moves between the fields, Esc closes (a version: back to now). A
 * click in the page puts the typing back in the page; the bar stays.
 * While viewing, any key that would edit goes back to now instead.
 */
#include "findbar.h"
#include "editor.h"
#include "journal.h"
#include "document.h"
#include "chrome.h"
#include "about.h"
#include "drawer.h"
#include "files.h"
#include "screen.h"
#include "ask.h"
#include <Quickdraw.h>
#include <Fonts.h>
#include <Events.h>
#include <Memory.h>
#include <TextUtils.h>
#include <ToolUtils.h>
#include <TextEdit.h>

/* The bar is a window's top (0.06 review, comps B-E): a System 6 title
   bar, then a panel of rows; the page below is framed with a modal
   dialog's border (editor.c, Ed_SetFrame). */
#define kTitleH 19                       /* the title bar (its line at 18) */
#define kRowH   24                       /* a panel row: room for a default
                                            button's ring */
#define kHelpBody 86                     /* Help: Robert's text and the QR code */
#define kFieldX 76
#define kFieldW 170
#define kBtnX   318                      /* the two buttons on each row */
#define kBtnW1  60
#define kBtnW2  70

enum { kFocusPage, kFocusFind, kFocusRepl };

static WindowPtr gWin;
static char   gMode;                     /* 0 closed, 'f' find, 'h' a version, 'H' Help */
static Str63  gFind, gRepl;              /* copies of the fields' text */
static TEHandle gFindTE, gReplTE;        /* the fields: real TextEdit, so
                                            double-click, drag-select, arrows
                                            and the clipboard work as anywhere */
static Boolean gSearchDirty;             /* the Find field changed: search at a pause */
static unsigned long gTyped;
static short  gFocus;
static long   gCount, gBefore;           /* "2 of 3": gBefore + 1 of gCount */
static Boolean gAsking;                  /* Help: a question, its answers */
static long    gAnsA[5], gAnsB[5];
static short   gAnsN, gAnsAt;
static unsigned long gSeenEdit;          /* recount after the page changes */
static Boolean gTK;                      /* TK mode: Next TK, the TK rule */
static void SetTK(Boolean on);
static Rect   gFindR, gReplR, gPrevR, gNextR, gReplB, gAllB, gCloseR;
static Boolean gWithRepl;                /* Find and Replace: the second row
                                            (always, in the find window) */
static Rect    gPendOrigin, gOrigin;     /* the drawer row it opened from */
static Boolean gPend, gHasOrigin;        /* (opened by keyboard: none) */
static Boolean gHelpFolded;              /* Help: the text and code folded away */
static Rect    gFoldR;                   /* Help: the disclosure triangle */

/* the version being viewed */
#define kMaxVers 60
static JRVersion gVers[kMaxVers];
static short  gVersN, gVersAt;

static void UIFont(short size, Style face)
{
    TextFont(3);                         /* Geneva */
    TextSize(size);
    TextFace(face);
}

static void CStr(const char *c, unsigned char *p)
{
    p[0] = 0;
    while (*c && p[0] < 250) p[++p[0]] = (unsigned char)*c++;
}

static void Cat(unsigned char *p, const unsigned char *q)
{
    short i;
    for (i = 1; i <= q[0] && p[0] < 250; i++) p[++p[0]] = q[i];
}

Boolean Bar_IsOpen(void) { return gMode != 0; }
Boolean Bar_IsViewing(void) { return gMode == 'h' || gMode == 'H'; }   /* read only */
Boolean Bar_IsHelp(void) { return gMode == 'H'; }
short   Bar_Height(void)
{
    if (!gMode) return 0;
    if (gMode == 'H') return kTitleH + (gHelpFolded ? 0 : kHelpBody) + kRowH + 1;
    if (gMode == 'f' && gWithRepl) return kTitleH + 2 * kRowH + 1;
    return kTitleH + kRowH + 1;
}
static short FindTop(void) { return gMode == 'H' && !gHelpFolded ? kTitleH + kHelpBody : kTitleH; }

/* ---- drawing ------------------------------------------------------------ */

/* The two fields are TextEdit records in the window, made once. */
static void MakeFields(void)
{
    Rect r;
    if (gFindTE) return;
    SetPort(gWin);
    UIFont(10, 0);                       /* TENew takes the port's font */
    SetRect(&r, 0, 0, 100, 14);
    gFindTE = TENew(&r, &r);
    gReplTE = TENew(&r, &r);
    if (gFindTE) (**gFindTE).crOnly = -1;   /* one line each */
    if (gReplTE) (**gReplTE).crOnly = -1;
}

/* One line, and a highlight that stops at the last letter. TextEdit
   highlights a selection that reaches the end of the text out to the
   right edge of the destination rectangle, so that edge is kept just
   past the text (crOnly keeps it one line however narrow). While an edit
   is made the edge goes out to the field's, so nothing is left behind. */
/* One line, and a highlight that stops at the last letter. TextEdit
   highlights a selection that reaches the end of the text, or a drag,
   out to the edge of its rectangles; so both the destination and the
   visible rectangle are kept just past the text (TextEdit can't draw
   outside the visible one), and crOnly keeps it one line. While an edit
   is made they go out to the field's inside, so nothing is left behind. */
static Rect gFindIn, gReplIn;            /* each field's whole inside */
static Rect *InsideOf(TEHandle te) { return te == gFindTE ? &gFindIn : &gReplIn; }

static void WidenField(TEHandle te)
{
    (**te).destRect.right = (**te).viewRect.right = InsideOf(te)->right;
}

static void FitField(TEHandle te)
{
    short w, right;
    SetPort(gWin);
    UIFont(10, 0);                       /* the fields' font (TENew took it) */
    HLock((**te).hText);
    w = TextWidth(*(**te).hText, 0, (**te).teLength);
    HUnlock((**te).hText);
    right = (**te).destRect.left + w + 2;   /* (room for the caret) */
    if (right > InsideOf(te)->right) {   /* longer than the field */
        (**te).viewRect.right = InsideOf(te)->right;
        (**te).destRect.right = InsideOf(te)->right + 2000;
    } else
        (**te).viewRect.right = (**te).destRect.right = right;
}

static void PlaceField(TEHandle te, const Rect *frame)
{
    Rect r = *frame;
    InsetRect(&r, 3, 2);                 /* the Dialog Manager's 3 px inside */
    if (EqualRect(&r, InsideOf(te))) return;
    *InsideOf(te) = r;
    (**te).crOnly = -1;                  /* one line: never wraps */
    (**te).destRect = r;
    (**te).viewRect = r;
    TECalText(te);
    FitField(te);
}

static void DrawField(Rect *r, TEHandle te)
{
    if (!te) return;
    EraseRect(r);
    FrameRect(r);
    PlaceField(te, r);
    TEUpdate(InsideOf(te), te);
}

/* The field's text, into a Pascal string (60 at most). */
static void FieldText(TEHandle te, unsigned char *p)
{
    long n = (**te).teLength;
    if (n > 60) n = 60;
    BlockMove(*(**te).hText, p + 1, n);
    p[0] = (unsigned char)n;
}

static void SetFieldText(TEHandle te, const unsigned char *p)
{
    MakeFields();
    if (te == NULL) te = gFindTE;        /* the fields were made just now */
    WidenField(te);
    TESetText(p + 1, p[0], te);
    FitField(te);
    TESetSelect(p[0], p[0], te);
}

/* Before using the search: the Find field's latest text. */
static void SyncFind(void)
{
    if (!gFindTE) return;
    FieldText(gFindTE, gFind);
    FieldText(gReplTE, gRepl);
}

/* A Mac push button; the default one (Return) wears the thick ring. */
static void DrawButton(Rect *r, const char *label, Boolean isDefault)
{
    Str63 t;
    Rect ring = *r;
    CStr(label, t);
    InsetRect(&ring, -4, -4);
    EraseRect(&ring);
    FrameRoundRect(r, 12, 12);
    if (isDefault) { PenSize(3, 3); FrameRoundRect(&ring, 18, 18); PenNormal(); }
    UIFont(10, 0);
    MoveTo((r->left + r->right - StringWidth(t)) / 2, r->bottom - 4);
    DrawString(t);
}

/* Pressed: inverted while the mouse holds it, as the Mac's own buttons. */
static Boolean TrackButton(Rect *r)
{
    Boolean in = true;
    Point m;
    SetPort(gWin);
    InvertRoundRect(r, 12, 12);
    while (StillDown()) {
        GetMouse(&m);
        if (PtInRect(m, r) != in) { in = !in; InvertRoundRect(r, 12, 12); }
    }
    if (in) InvertRoundRect(r, 12, 12);
    return in;
}

/* A System 6 window's title bar: six fine stripes, the title in a white
   gap at the centre, the close box at the left. */
static void TitleBar(const unsigned char *title)
{
    Rect r;
    short k, w, right = gWin->portRect.right;
    SetRect(&r, 0, 0, right, kTitleH);
    EraseRect(&r);
    for (k = 0; k < 6; k++) { MoveTo(1, 3 + k * 2); LineTo(right - 2, 3 + k * 2); }
    UIFont(12, 0);                       /* the system font's size */
    TextFont(0);                         /* Chicago, as a title bar has it */
    w = StringWidth(title);
    SetRect(&r, (right - w) / 2 - 8, 1, (right + w) / 2 + 8, kTitleH - 2);
    EraseRect(&r);
    MoveTo((right - w) / 2, 14);
    DrawString(title);
    SetRect(&gCloseR, 8, 3, 21, 16);     /* the close box, in its white gap */
    r = gCloseR; InsetRect(&r, -2, 0);
    EraseRect(&r);
    SetRect(&r, gCloseR.left + 1, gCloseR.top + 1, gCloseR.right - 1, gCloseR.bottom - 1);
    FrameRect(&r);
    MoveTo(0, kTitleH - 1); LineTo(right, kTitleH - 1);
}

static void CountText(unsigned char *t)
{
    Str31 n;
    t[0] = 0;
    if (!gFind[0]) return;
    if (!gCount) { CStr("Not found", t); return; }
    if (gAsking) { CStr("Answer ", t); }
    NumToString(gBefore + 1 > gCount ? gCount : gBefore + 1, n); Cat(t, n);
    CStr(" of ", n); Cat(t, n);
    NumToString(gCount, n); Cat(t, n);
}

static void DrawFindRow(short top)
{
    Rect r;
    Str63 t;
    UIFont(10, 0);
    CStr(gTK ? "TKs:" : gMode == 'H' ? "Search:" : "Find:", t);   /* Find: your own
                                            writing (the page, History); Search:
                                            someone else's (Help) */
    MoveTo(14, top + 16); DrawString(t);
    SetRect(&gFindR, kFieldX, top + 4, kFieldX + kFieldW, top + 20);
    DrawField(&gFindR, gFindTE);
    SetRect(&r, gFindR.right + 4, top + 2, kBtnX - 6, top + 22);
    EraseRect(&r);
    CountText(t);
    UIFont(9, 0);
    MoveTo(gFindR.right + 8, top + 16); DrawString(t);
    SetRect(&gNextR, kBtnX, top + 4, kBtnX + kBtnW1, top + 20);
    SetRect(&gPrevR, gNextR.right + 12, top + 4, gNextR.right + 12 + kBtnW2, top + 20);
    if (gMode == 'h') {                  /* a version: step through them */
        DrawButton(&gNextR, "Older", false);
        DrawButton(&gPrevR, "Newer", false);
    } else {
        DrawButton(&gNextR, "Next", true);   /* Return */
        DrawButton(&gPrevR, "Previous", false);
    }
}

static void VersionLabel(unsigned char *t)
{
    Str31 n, s;
    t[0] = 0;
    s[0] = 0;                            /* (the stamp appends) */
    Doc_VersionStamp(gVers[gVersAt].time, s);
    {   short k; for (k = 1; k <= s[0]; k++) if (s[k] == '.') s[k] = ':'; }
    Cat(t, s);
    CStr(", ", n); Cat(t, n);
    NumToString(gVersN - gVersAt, n); Cat(t, n);   /* 1 = the latest */
    CStr(" of ", n); Cat(t, n);
    NumToString(gVersN, n); Cat(t, n);
}

/* Help's disclosure triangle, at the right of its title bar: pointing
   down while the text and QR code show, right when they're folded away
   (as the Finder's list views fold a folder). */
static void DrawFold(void)
{
    Rect r;
    PolyHandle p;
    short x, y, right = gWin->portRect.right;
    SetRect(&gFoldR, right - 24, 2, right - 8, kTitleH - 2);
    r = gFoldR; InsetRect(&r, -3, 0);
    EraseRect(&r);
    x = gFoldR.left + 3; y = gFoldR.top + 3;
    p = OpenPoly();
    if (gHelpFolded) { MoveTo(x + 2, y); LineTo(x + 8, y + 5); LineTo(x + 2, y + 10); LineTo(x + 2, y); }
    else { MoveTo(x, y + 2); LineTo(x + 10, y + 2); LineTo(x + 5, y + 8); LineTo(x, y + 2); }
    ClosePoly();
    PaintPoly(p);
    KillPoly(p);
}

/* Fold or unfold Help's header: the text and code go (or come back) and
   the page moves to the bar's new edge, all shown at once (Robert, 204:
   the sliding steps were slow). Remembered between launches. */
static void Quiet(Boolean on);
static void MarkStart(const char *what);
static void Mark(const char *label);
static Boolean gQuietBarOnly;            /* the page took care of itself */

static void ToggleHelpFold(void)
{
    static Prefs pr;
    MarkStart("Fold");
    Quiet(true);
    gHelpFolded = !gHelpFolded;
    Ed_Hold(false);                      /* the page slides itself, off screen */
    Ed_ShiftFrame(Bar_Height() - 20);    /* to the bar's new edge */
    Ed_Hold(true);
    Mark("slide");
    gQuietBarOnly = true;
    Quiet(false);                        /* text and code in or out at once */
    Prefs_Load(&pr);                     /* remembered: after it's shown */
    pr.helpFolded = gHelpFolded;
    Prefs_Save(&pr);
}

/* Opening, closing, folding and changing what the window shows draw once,
   whole: between Quiet(true) and Quiet(false) nothing reaches the screen
   (the editor holds, the bar skips drawing, the window is composed off
   screen), and the end draws the bar and page once and shows them in one
   CopyBits. Robert, 204: Help drew in pieces, its fold in slow steps. */
static Boolean gQuiet;
static short   gQuietN;
static Boolean gQuietHeld;               /* the editor was held already */

/* Window Timing (Cmd-K, test builds): where the last open, fold or close
   spent its time, in ticks, so the slow part is measured, not guessed. */
#define kMarks 8
static unsigned long gMarkT[kMarks];
static const char   *gMarkL[kMarks];
static short         gMarkN;
static const char   *gMarkWhat = "";
static void MarkStart(const char *what) { gMarkWhat = what; gMarkN = 0; gMarkT[0] = TickCount(); gMarkL[0] = ""; gMarkN = 1; }
static void Mark(const char *label) { if (gMarkN < kMarks) { gMarkT[gMarkN] = TickCount(); gMarkL[gMarkN++] = label; } }

static void Tenths(unsigned char *s, const char *label, unsigned long ticks)
{
    unsigned long t = (ticks * 10 + 3) / 6;     /* hundredths of a second */
    if (s[0]) { s[++s[0]] = ','; s[++s[0]] = ' '; }
    while (*label && s[0] < 90) s[++s[0]] = (unsigned char)*label++;
    s[++s[0]] = ' ';
    if (t >= 100) s[++s[0]] = (unsigned char)('0' + t / 100 % 10);
    s[++s[0]] = (unsigned char)('0' + t / 10 % 10);
    s[++s[0]] = '.';
    s[++s[0]] = (unsigned char)('0' + t % 10);
}

void Bar_ShowTiming(void)
{
    unsigned char m[120];
    short i;
    m[0] = 0;
    if (gMarkN < 2) { CStr("Open Help or History first", m); Chrome_ShowMessage(m, 4); return; }
    Tenths(m, gMarkWhat, gMarkT[gMarkN - 1] - gMarkT[0]);
    m[++m[0]] = ':';
    for (i = 1; i < gMarkN && m[0] < 100; i++) {
        unsigned char part[40];
        part[0] = 0;
        Tenths(part, gMarkL[i], gMarkT[i] - gMarkT[i - 1]);
        m[++m[0]] = ' ';
        {   short k; for (k = 1; k <= part[0] && m[0] < 118; k++) m[++m[0]] = part[k]; }
        if (i < gMarkN - 1 && m[0] < 118) m[++m[0]] = ',';
    }
    Chrome_ShowMessage(m, 10);
}

static void Quiet(Boolean on)
{
    Rect r;
    if (on) {
        if (gQuietN++ > 0) return;
        Scr_Begin(gWin);
        gQuietHeld = Ed_IsHeld();
        Ed_Hold(true);
        gQuiet = true;
        return;
    }
    if (gQuietN == 0 || --gQuietN > 0) return;
    gQuiet = false;
    Ed_Hold(gQuietHeld);
    Mark("work");
    if (!gQuietHeld && gWin && gQuietBarOnly) {
        Bar_Draw();                      /* the page slid on its own */
        Mark("bar");
    } else if (!gQuietHeld && gWin) {
        SetPort(gWin);
        r = gWin->portRect;              /* start clean (off screen: no flash), */
        EraseRect(&r);                   /* so nothing of the drawer stays */
        Bar_Draw();
        Mark("bar");
        Ed_DrawAll();
        if (!gMode) Chrome_Draw();
        Mark("page");
    }
    gQuietBarOnly = false;
    Scr_End();
    Mark("show");
}

void Bar_Draw(void)
{
    Rect r;
    Str63 t;
    unsigned char lab[100];
    if (!gMode || !gWin || gQuiet) return;
    SetPort(gWin);
    SetRect(&r, 0, 0, gWin->portRect.right, Bar_Height());
    EraseRect(&r);
    if (gMode == 'H') {                  /* Help: the title, the text and code */
        short qx = gWin->portRect.right - 12 - QR_Width(kIssuesURL, 2);
        CStr("Help", t);
        TitleBar(t);
        DrawFold();
        if (!gHelpFolded) {
        UIFont(10, 0);                   /* Robert's words, beside the code */
        About_Wrap("Thank you for using Mac MD Write. The Product Guide and this "
                   "Help section are here to help you get unstuck with using the "
                   "app. But if you get stuck, use your fancy phone and scan the "
                   "QR code. It opens a link to GitHub where you can create an "
                   "\"Issue\" with your question, or feedback.",
                   14, kTitleH + 15, qx - 14 - 14, 13);
        QR_Draw(kIssuesURL, qx, kTitleH + 2, 2);
        }
    } else if (gMode == 'h') {           /* a version: its date, where it sits */
        VersionLabel(lab);
        TitleBar(lab);
    } else {
        CStr(gTK ? "Find TKs" : gWithRepl ? "Find and Replace" : "Find", t);
        TitleBar(t);
        if (gWithRepl) {
            short top = kTitleH + kRowH;
            UIFont(10, 0);
            CStr("Replace:", t);
            MoveTo(14, top + 16); DrawString(t);
            SetRect(&gReplR, kFieldX, top + 4, kFieldX + kFieldW, top + 20);
            DrawField(&gReplR, gReplTE);
            SetRect(&gReplB, kBtnX, top + 4, kBtnX + kBtnW1, top + 20);
            SetRect(&gAllB, gReplB.right + 12, top + 4, gReplB.right + 12 + kBtnW2, top + 20);
            DrawButton(&gReplB, "Replace", false);
            DrawButton(&gAllB, "Replace All", false);
        }
    }
    DrawFindRow(FindTop());
    MoveTo(0, Bar_Height() - 1);
    LineTo(gWin->portRect.right, Bar_Height() - 1);
}

static void RedrawFields(void);

/* Where typing goes. While a field has it, the page's cursor rests (one
   blinking cursor, in the field); the current match stays selected. */
static void Focus(short f)
{
    MakeFields();
    gFocus = f;
    SetPort(gWin);
    if (f == kFocusFind) { TEDeactivate(gReplTE); TEActivate(gFindTE); }
    else if (f == kFocusRepl) { TEDeactivate(gFindTE); TEActivate(gReplTE); }
    else { TEDeactivate(gFindTE); TEDeactivate(gReplTE); }
    Ed_Activate(f == kFocusPage);
}

static void RedrawFields(void)
{
    if (!gMode) return;
    SetPort(gWin);
    DrawFindRow(FindTop());
    if (gMode == 'f' && gWithRepl) DrawField(&gReplR, gReplTE);
}

/* ---- finding -------------------------------------------------------------- */

static void Recount(void)
{
    long a, b;
    if (gAsking) { gCount = gAnsN; gBefore = gAnsAt; gSeenEdit = Ed_LastEditTick(); return; }
    Ed_SelRange(&a, &b);
    gCount = Ed_CountMatches(gFind, a, &gBefore);
    gSeenEdit = Ed_LastEditTick();
}

/* Select the next (dir 1) or previous (-1) match; from the selection.
   fromStart: while typing the search (no beep when there's no match yet). */
static void Retarget(void);

static Boolean Go(short dir, Boolean fromStart)
{
    long a, b, at;
    if (gSearchDirty && gMode == 'H') { gSearchDirty = false; SyncFind(); Retarget(); return true; }
    if (gSearchDirty) { gSearchDirty = false; SyncFind(); Ed_SetHighlight(gFind); }
    if (gAsking) {                       /* Help: the next (or previous) answer */
        if (!gAnsN) { if (!fromStart) SysBeep(1); return false; }
        gAnsAt = (short)((gAnsAt + dir + gAnsN) % gAnsN);
        Ed_Select(gAnsA[gAnsAt], gAnsB[gAnsAt]);
        Recount();
        RedrawFields();
        return true;
    }
    if (!gFind[0]) return false;
    Ed_SelRange(&a, &b);
    at = Ed_FindFrom(gFind, fromStart ? a : (dir > 0 ? b : a), dir);
    if (at < 0) {                        /* "Not found" says it */
        Recount();
        RedrawFields();
        if (!fromStart) SysBeep(1);
        return false;
    }
    Ed_Select(at, at + gFind[0]);
    Recount();
    RedrawFields();
    return true;
}

/* The find text changed: show the first match at or after the cursor. */
static void Retarget(void)
{
    gAsking = false;
    if (gMode == 'H' && gFind[0]
        && (Ask_IsQuestion((const char *)gFind + 1, gFind[0]) || Ed_FindFrom(gFind, 0, 1) < 0)) {
        gAsking = true;                  /* "how do I…": the best answers */
        Ed_SetHighlight(NULL);
        gAnsN = Help_Answer(gFind, gAnsA, gAnsB, 5);
        gAnsAt = 0;
        if (gAnsN) Ed_Select(gAnsA[0], gAnsB[0]);
        Recount();
        RedrawFields();
        return;
    }
    Ed_SetHighlight(gFind);
    if (gFind[0]) Go(1, true);
    else { gCount = gBefore = 0; RedrawFields(); }
}

void Bar_Next(short dir)
{
    if (gSearchDirty) { gSearchDirty = false; SyncFind(); Ed_SetHighlight(gFind); }
    if (!gFind[0]) { Bar_OpenFind(); return; }
    if (!gMode) Bar_OpenFind();
    Go(dir, false);
}

/* ---- opening and closing -------------------------------------------------- */

void Bar_Init(WindowPtr w) { gWin = w; }

/* The drawer row the next window opens from: closing it zooms back there,
   as the Finder sends a closing window back to its icon. */
void Bar_SetOrigin(const Rect *r)
{
    gPendOrigin = *r;
    gPend = true;
    if (gMode) { gOrigin = *r; gHasOrigin = true; gPend = false; }   /* already open */
}

static void BarOpen(char mode)
{
    gHasOrigin = gPend;                  /* from the drawer, or not */
    gOrigin = gPendOrigin;
    gPend = false;
    gMode = mode;
    Focus(kFocusFind);
    Chrome_HideForView();                /* a window: no word count or clock */
    Ed_SetFrame(true, Bar_Height() - 20);   /* below the bar (the strip's 20 px
                                            are already allowed), framed */
    Ed_SetHighlight(gFind);
    Recount();
    Bar_Draw();
}

/* Next TK: the find bar in TK mode, on the next TK after the cursor. */
void Bar_NextTK(void)
{
    Quiet(true);
    if (gMode != 'f' && gMode != 'h' && gMode != 'H') { gWithRepl = true; BarOpen('f'); }
    SetTK(true);
    CStr("TK", gFind);
    SetFieldText(gFindTE, gFind);
    Focus(kFocusPage);                   /* keep writing; Cmd-G steps */
    Ed_SetHighlight(gFind);
    Go(1, false);
    Quiet(false);
}

void Bar_OpenFind(void)
{
    if (gMode == 'h' || gMode == 'H') { Focus(kFocusFind); RedrawFields(); return; }
    if (gMode == 'f') { Focus(kFocusFind); RedrawFields(); return; }
    gWithRepl = true;                    /* one window: Find and Replace */
    Quiet(true);
    BarOpen('f');
    Quiet(false);
}

void Bar_Close(void)
{
    Rect r;
    if (!gMode) return;
    MarkStart("Close");
    Quiet(true);                         /* the page comes back at once */
    SetPort(gWin);
    SetRect(&r, 0, 0, gWin->portRect.right, Bar_Height());
    EraseRect(&r);                       /* nothing else paints the top row */
    if (gMode == 'h' || gMode == 'H') Ed_ViewEnd();   /* back to the live text */
    gMode = 0;
    gAsking = false;
    Focus(kFocusPage);
    SetTK(false);
    Ed_SetHighlight(NULL);
    gWithRepl = false;
    Ed_SetFrame(false, 0);               /* the page, unframed */
    Quiet(false);
    if (gHasOrigin && gWin) {            /* back to the row it came from */
        gHasOrigin = false;
        Drawer_Zoom(&gWin->portRect, &gOrigin);
    }
    Chrome_DisarmHover();                /* the close box sits where the drawer's
                                            button is: resting there isn't asking
                                            for the drawer (Robert, 215) */
}

/* ---- viewing a version ---------------------------------------------------- */

static Boolean ShowVersion(short i)
{
    Ptr t;
    long len;
    if (i < 0 || i >= gVersN) { SysBeep(1); return false; }
    if (!JR_BuildVersion(gVers[i].end, &t, &len)) { SysBeep(1); return false; }
    if (!Ed_ViewText(t, len, true)) { DisposePtr(t); SysBeep(1); return false; }
    DisposePtr(t);
    gVersAt = i;
    Ed_SetHighlight(gFind);
    Recount();
    Bar_Draw();
    return true;
}

/* View version i of the open document (History blade); i < 0: the latest. */
static Boolean View(short i)
{
    gVersN = JR_Versions(gVers, kMaxVers);
    if (!gVersN) { SysBeep(1); return false; }
    if (i < 0 || i >= gVersN) i = gVersN - 1;
    if (gMode == 'f') { gMode = 0; gWithRepl = false; }
    if (!ShowVersion(i)) return false;
    BarOpen('h');
    Chrome_HideForView();                /* no word count, clock or save dot */
    Focus(kFocusPage);                   /* reading first; Cmd-F to search */
    Bar_Draw();
    return true;
}

/* Help: a read-only page made from the command table (about.c). */
static Boolean Help(void)
{
    Ptr t;
    long len;
    if (gMode == 'H') return true;
    if (gMode == 'f') { gMode = 0; gWithRepl = false; }
    {   static Prefs pr;                 /* folded last time? */
        Prefs_Load(&pr);
        gHelpFolded = pr.helpFolded != 0;
    }
    if (!Help_Build(&t, &len)) { SysBeep(1); return false; }
    Mark("build");
    if (!Ed_ViewText(t, len, false)) { DisposePtr(t); SysBeep(1); return false; }
    DisposePtr(t);
    Mark("layout");
    BarOpen('H');
    Chrome_HideForView();                /* no word count or clock on Help */
    gFind[0] = 0;
    gAsking = false;
    SetFieldText(gFindTE, gFind);
    Ed_SetHighlight(gFind);
    Focus(kFocusPage);
    Bar_Draw();
    return true;
}

Boolean Bar_View(short i)
{
    Boolean ok;
    MarkStart("Version");
    Quiet(true);
    ok = View(i);
    Quiet(false);
    return ok;
}

Boolean Bar_Help(void)
{
    Boolean ok;
    MarkStart("Help");
    Quiet(true);
    ok = Help();
    Quiet(false);
    return ok;
}

void Bar_Step(short dir)                 /* -1 older, 1 newer */
{
    if (gMode != 'h') { SysBeep(1); return; }
    Quiet(true);                         /* the next version, whole */
    ShowVersion(gVersAt + dir);
    Quiet(false);
}

/* Cmd-K: Open This Version as a Copy, beside the document. */
void Bar_OpenCopy(void)
{
    Ptr t;
    long len;
    JRVersion v;
    if (gMode != 'h') { SysBeep(1); return; }
    v = gVers[gVersAt];
    Bar_Close();                         /* the live document comes back first */
    if (!JR_BuildVersion(v.end, &t, &len)) { SysBeep(1); return; }
    if (!Doc_OpenVersion(t, len, v.time)) SysBeep(1);
    DisposePtr(t);
}

/* ---- keys, clicks, idle ------------------------------------------------- */

static void SetTK(Boolean on)
{
    gTK = on;
    Ed_SetMatchTK(on);
}

/* A key while the bar is open: true if the bar took it. */
Boolean Bar_Key(EventRecord *ev)
{
    unsigned char ch = (unsigned char)(ev->message & charCodeMask);
    Boolean shift = (ev->modifiers & shiftKey) != 0;
    if (!gMode) return false;
    if (ch == 0x1B) { Bar_Close(); return true; }          /* Esc */
    if (gFocus == kFocusPage) {
        if (gMode == 'h' || gMode == 'H') {
            if (ch >= 0x1C && ch <= 0x1F) return false;    /* arrows move, select */
            Bar_Close();                 /* a key that would edit: back to now */
            return true;
        }
        return false;                    /* find: typing goes to the page */
    }
    if (ch == '\t') {
        if (gMode == 'f' && gWithRepl) Focus(gFocus == kFocusFind ? kFocusRepl : kFocusFind);
        RedrawFields();
        return true;
    }
    if (ch == '\r' || ch == 0x03) {
        if (gFocus == kFocusRepl) Bar_Replace(false);
        else Bar_Next(shift ? -1 : 1);
        return true;
    }
    if (shift && (ch == 0x1C || ch == 0x1D || ch == 0x1E || ch == 0x1F)) {
        /* Shift-arrows extend the selection, as on the page (TextEdit
           alone doesn't). The anchor stays; the moving end steps. Up and
           Down go to the field's start and end. */
        static TEHandle anchorTE;
        static long anchor, active;
        TEHandle te = gFocus == kFocusRepl ? gReplTE : gFindTE;
        long a = (**te).selStart, b = (**te).selEnd, n = (**te).teLength;
        Boolean known = anchorTE == te
            && ((anchor <= active && a == anchor && b == active)
             || (active < anchor && a == active && b == anchor));
        if (!known) {                    /* a new selection: anchor its far end */
            anchorTE = te;
            anchor = (ch == 0x1C || ch == 0x1E) ? b : a;
            active = (ch == 0x1C || ch == 0x1E) ? a : b;
        }
        if (ch == 0x1C && active > 0) active--;
        else if (ch == 0x1D && active < n) active++;
        else if (ch == 0x1E) active = 0;
        else if (ch == 0x1F) active = n;
        SetPort(gWin);
        TESetSelect(anchor < active ? anchor : active, anchor < active ? active : anchor, te);
        return true;
    }
    {   /* everything else is the field's: TextEdit types, deletes, moves
           the cursor with the arrows, replaces a selection */
        TEHandle te = gFocus == kFocusRepl ? gReplTE : gFindTE;
        long sel = (**te).selEnd - (**te).selStart;
        if (ch >= 0x20 && ch != 0x7F && (**te).teLength - sel >= 60) { SysBeep(1); return true; }
        SetPort(gWin);
        WidenField(te);
        TEKey((char)ch, te);
        FitField(te);
        if (te == gFindTE && (ch >= 0x20 || ch == 0x08)) {
            if (gTK) SetTK(false);       /* typing: an ordinary search again */
            gSearchDirty = true;         /* the search follows at a pause */
            gTyped = TickCount();
        }
    }
    return true;
}

/* Cmd-C, Cmd-X, Cmd-A while a field has the typing: true if taken. */
Boolean Bar_FieldCommand(char c)
{
    TEHandle te;
    if (!gMode || gFocus == kFocusPage) return false;
    te = gFocus == kFocusRepl ? gReplTE : gFindTE;
    SetPort(gWin);
    if (c == 'c' || c == 'x') {          /* the selection to the clipboard */
        long a = (**te).selStart, b = (**te).selEnd;
        if (b <= a) return true;
        HLock((**te).hText);
        if (ZeroScrap() == noErr)
            PutScrap(b - a, 'TEXT', *(**te).hText + a);
        HUnlock((**te).hText);
        if (c == 'x') { WidenField(te); TEDelete(te); FitField(te); }
    } else if (c == 'a')
        TESetSelect(0, 32767, te);
    else
        return false;
    if (c == 'x' && te == gFindTE) { gSearchDirty = true; gTyped = TickCount(); }
    return true;
}

/* Cmd-V into a field: the clipboard's text (one line, up to what fits). */
Boolean Bar_Paste(void)
{
    TEHandle te;
    if (!gMode || gFocus == kFocusPage) return false;
    te = gFocus == kFocusRepl ? gReplTE : gFindTE;
    SetPort(gWin);
    {
        Handle h = NewHandle(0);
        long off, n = h ? GetScrap(h, 'TEXT', &off) : 0;
        long k, sel = (**te).selEnd - (**te).selStart;
        if (n > 0) {                     /* one line: stop at a return */
            for (k = 0; k < n && (*h)[k] != '\r' && (*h)[k] != '\n'; k++) ;
            n = k;
        }
        if (n > 0 && (**te).teLength - sel + n <= 60) {
            HLock(h);
            WidenField(te);
            TEDelete(te);
            TEInsert(*h, n, te);
            FitField(te);
            HUnlock(h);
        } else
            SysBeep(1);
        if (h) DisposeHandle(h);
    }
    if (te == gFindTE) { gSearchDirty = true; gTyped = TickCount(); }
    return true;
}

void Bar_Replace(Boolean all)
{
    long a, b, n;
    SyncFind();
    if (gSearchDirty) { gSearchDirty = false; Ed_SetHighlight(gFind); }
    if (gMode != 'f' || !gFind[0]) { SysBeep(1); return; }
    if (all) {
        unsigned char msg[64];
        Str31 num;
        n = Ed_ReplaceAll(gFind, gRepl);
        if (n < 0) { SysBeep(1); return; }
        NumToString(n, num);
        msg[0] = 0; Cat(msg, num);
        CStr(" replaced", num); Cat(msg, num);
        Recount();
        Bar_Draw();
        Chrome_ShowMessage(msg, 3);      /* the bar covers the strip: shows on close */
        return;
    }
    Ed_SelRange(&a, &b);                 /* the current match, if selected */
    if (b - a != gFind[0] || Ed_FindFrom(gFind, a, 1) != a) { Go(1, true); return; }
    Ed_ReplaceSelection(gRepl);
    Go(1, false);                        /* on to the next */
}

/* A click: true if it was in the bar. A click in the page gives the
   typing back to the page and leaves the bar open. */
Boolean Bar_Click(Point pt, Boolean shift)
{
    if (!gMode) return false;
    if (pt.v >= Bar_Height()) {
        if (gFocus != kFocusPage) { Focus(kFocusPage); RedrawFields(); }
        return false;
    }
    if (PtInRect(pt, &gFindR)) {         /* TextEdit: click, double-click, drag */
        if (gFocus != kFocusFind) Focus(kFocusFind);
        SetPort(gWin);
        TEClick(pt, shift, gFindTE);
        return true;
    }
    if (gMode == 'H' && PtInRect(pt, &gFoldR)) {   /* Help: fold, unfold */
        ToggleHelpFold();
        return true;
    }
    if (PtInRect(pt, &gCloseR)) {        /* the close box: as Esc */
        Rect r = gCloseR;
        InsetRect(&r, 1, 1);
        InvertRect(&r);
        while (StillDown()) ;
        Bar_Close();
        return true;
    }
    if (gMode == 'f' && gWithRepl && PtInRect(pt, &gReplR)) {
        if (gFocus != kFocusRepl) Focus(kFocusRepl);
        SetPort(gWin);
        TEClick(pt, shift, gReplTE);
        return true;
    }
    if (PtInRect(pt, &gNextR)) {         /* Next, or Older on a version */
        if (TrackButton(&gNextR)) { if (gMode == 'h') Bar_Step(-1); else Go(1, false); }
    } else if (PtInRect(pt, &gPrevR)) {  /* Previous, or Newer */
        if (TrackButton(&gPrevR)) { if (gMode == 'h') Bar_Step(1); else Go(-1, false); }
    } else if (gMode == 'f' && gWithRepl && PtInRect(pt, &gReplB)) {
        if (TrackButton(&gReplB)) Bar_Replace(false);
    } else if (gMode == 'f' && gWithRepl && PtInRect(pt, &gAllB)) {
        if (TrackButton(&gAllB)) Bar_Replace(true);
    }
    RedrawFields();
    return true;
}

void Bar_Idle(void)
{
    if (!gMode) return;
    if (Ed_LastEditTick() != gSeenEdit   /* recount at a pause, not per key: */
        && TickCount() - Ed_LastEditTick() >= 30) {   /* a long page on a Plus */
        Recount();
        RedrawFields();
    }
    if (gFocus == kFocusFind && gFindTE) { SetPort(gWin); TEIdle(gFindTE); }
    if (gFocus == kFocusRepl && gReplTE) { SetPort(gWin); TEIdle(gReplTE); }
    if (gSearchDirty && TickCount() - gTyped >= 15) {   /* a quarter second */
        gSearchDirty = false;
        SyncFind();
        Retarget();                      /* boxes, the first match, "2 of 3" */
    }
}
