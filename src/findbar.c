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
#include <Quickdraw.h>
#include <Fonts.h>
#include <Events.h>
#include <Memory.h>
#include <TextUtils.h>
#include <ToolUtils.h>
#include <TextEdit.h>

#define kRowH   22
#define kBarH   (2 * kRowH)              /* both rows, always */
#define kHelpPanel 90                    /* Help: the header with the QR code */
#define kHelpH  (20 + kHelpPanel + kRowH)
#define kLabelW 52
#define kFieldX 60
#define kFieldW 170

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
static unsigned long gSeenEdit;          /* recount after the page changes */
static Boolean gTK;                      /* TK mode: Next TK, the TK rule */
static void SetTK(Boolean on);
static Rect   gFindR, gReplR, gPrevR, gNextR, gReplB, gAllB;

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
short   Bar_Height(void) { return gMode == 'H' ? kHelpH : gMode ? kBarH : 0; }
static short FindTop(void) { return gMode == 'H' ? 20 + kHelpPanel : gMode == 'h' ? kRowH : 0; }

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

static void DrawButton(Rect *r, const char *label)
{
    Str63 t;
    CStr(label, t);
    EraseRect(r);
    FrameRoundRect(r, 10, 10);
    UIFont(10, 0);
    MoveTo((r->left + r->right - StringWidth(t)) / 2, r->bottom - 4);
    DrawString(t);
}

static void DrawArrows(void)
{
    PolyHandle p;
    p = OpenPoly();                      /* previous: points left */
    MoveTo(gPrevR.left, gPrevR.top + 5); LineTo(gPrevR.left + 6, gPrevR.top);
    LineTo(gPrevR.left + 6, gPrevR.top + 10); LineTo(gPrevR.left, gPrevR.top + 5);
    ClosePoly(); PaintPoly(p); KillPoly(p);
    p = OpenPoly();                      /* next: points right */
    MoveTo(gNextR.left, gNextR.top); LineTo(gNextR.left + 6, gNextR.top + 5);
    LineTo(gNextR.left, gNextR.top + 10); LineTo(gNextR.left, gNextR.top);
    ClosePoly(); PaintPoly(p); KillPoly(p);
}

static void CountText(unsigned char *t)
{
    Str31 n;
    t[0] = 0;
    if (!gFind[0]) return;
    if (!gCount) { CStr("Not found", t); return; }
    NumToString(gBefore + 1 > gCount ? gCount : gBefore + 1, n); Cat(t, n);
    CStr(" of ", n); Cat(t, n);
    NumToString(gCount, n); Cat(t, n);
}

static void DrawFindRow(short top)
{
    Rect r;
    Str63 t;
    UIFont(10, 0);
    CStr(gTK ? "TKs" : gMode == 'H' ? "Search" : "Find", t);   /* Help says Search */
    MoveTo(10, top + 15); DrawString(t);
    SetRect(&gFindR, kFieldX, top + 3, kFieldX + kFieldW, top + 19);
    DrawField(&gFindR, gFindTE);
    SetRect(&r, gFindR.right + 6, top + 2, gFindR.right + 70, top + 19);
    EraseRect(&r);
    CountText(t);
    UIFont(9, 0);
    MoveTo(gFindR.right + 10, top + 15); DrawString(t);
    SetRect(&gPrevR, gFindR.right + 76, top + 6, gFindR.right + 83, top + 17);
    SetRect(&gNextR, gFindR.right + 94, top + 6, gFindR.right + 101, top + 17);
    DrawArrows();
}

static void VersionLabel(unsigned char *t)
{
    Str31 n, s;
    CStr("Viewing ", t);
    s[0] = 0;                            /* (the stamp appends) */
    Doc_VersionStamp(gVers[gVersAt].time, s);
    {   short k; for (k = 1; k <= s[0]; k++) if (s[k] == '.') s[k] = ':'; }
    Cat(t, s);
    CStr("  (", n); Cat(t, n);
    NumToString(gVersN - gVersAt, n); Cat(t, n);   /* 1 = the latest */
    CStr(" of ", n); Cat(t, n);
    NumToString(gVersN, n); Cat(t, n);
    CStr(")", n); Cat(t, n);
}

void Bar_Draw(void)
{
    Rect r;
    Str63 t;
    unsigned char lab[100];
    if (!gMode || !gWin) return;
    SetPort(gWin);
    SetRect(&r, 0, 0, gWin->portRect.right, Bar_Height());
    EraseRect(&r);
    if (gMode == 'H') {                  /* Help: black strip, then the header */
        short qx = gWin->portRect.right - 12 - QR_Width(2);
        SetRect(&r, 0, 0, gWin->portRect.right, 18);
        PaintRect(&r);
        TextMode(srcBic);
        UIFont(10, bold);
        CStr("Help", t); MoveTo(10, 13); DrawString(t);
        UIFont(9, 0);
        CStr("Esc returns to your writing", t);
        MoveTo(gWin->portRect.right - 8 - StringWidth(t), 13); DrawString(t);
        TextMode(srcOr);
        UIFont(10, 0);                   /* Robert's words, wrapped beside the code */
        About_Wrap("Thank you for using Mac MD Write. The Product Guide and this "
                   "Help section are here to help you get unstuck with using the "
                   "app. But if you get stuck, use your fancy phone and scan the "
                   "QR code. It opens a link to GitHub where you can create an "
                   "\"Issue\" with your question, or feedback.",
                   14, 36, qx - 14 - 14, 13);
        QR_Draw(qx, 22, 2);
        MoveTo(0, 20 + kHelpPanel - 1);
        LineTo(gWin->portRect.right, 20 + kHelpPanel - 1);
        DrawFindRow(FindTop());
    } else if (gMode == 'h') {           /* not the live text: black strip */
        SetRect(&r, 0, 0, gWin->portRect.right, kRowH - 2);
        PaintRect(&r);
        TextMode(srcBic);                /* white on black */
        UIFont(10, 0);
        VersionLabel(lab);
        MoveTo(10, 14); DrawString(lab);
        UIFont(9, 0);
        CStr("Cmd-< older   Cmd-> newer   Esc: now", t);
        MoveTo(gWin->portRect.right - 8 - StringWidth(t), 14); DrawString(t);
        TextMode(srcOr);
        DrawFindRow(kRowH);
    } else {
        DrawFindRow(0);
        UIFont(9, 0);
        CStr("Esc closes", t);
        MoveTo(gWin->portRect.right - 8 - StringWidth(t), 15); DrawString(t);
        UIFont(10, 0);
        CStr("Replace", t);
        MoveTo(10, kRowH + 15); DrawString(t);
        SetRect(&gReplR, kFieldX, kRowH + 3, kFieldX + kFieldW, kRowH + 19);
        DrawField(&gReplR, gReplTE);
        SetRect(&gReplB, gReplR.right + 12, kRowH + 3, gReplR.right + 80, kRowH + 19);
        SetRect(&gAllB, gReplB.right + 10, kRowH + 3, gReplB.right + 100, kRowH + 19);
        DrawButton(&gReplB, "Replace");
        DrawButton(&gAllB, "Replace All");
    }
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
    if (gMode == 'f') DrawField(&gReplR, gReplTE);
}

/* ---- finding -------------------------------------------------------------- */

static void Recount(void)
{
    long a, b;
    Ed_SelRange(&a, &b);
    gCount = Ed_CountMatches(gFind, a, &gBefore);
    gSeenEdit = Ed_LastEditTick();
}

/* Select the next (dir 1) or previous (-1) match; from the selection.
   fromStart: while typing the search (no beep when there's no match yet). */
static Boolean Go(short dir, Boolean fromStart)
{
    long a, b, at;
    if (gSearchDirty) { gSearchDirty = false; SyncFind(); Ed_SetHighlight(gFind); }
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

static void BarOpen(char mode)
{
    gMode = mode;
    Focus(kFocusFind);
    Ed_SetTopInset(Bar_Height() - 20);   /* below the bar (the strip's 20 px
                                            are already allowed) */
    Ed_SetHighlight(gFind);
    Recount();
    Bar_Draw();
}

/* Next TK: the find bar in TK mode, on the next TK after the cursor. */
void Bar_NextTK(void)
{
    if (gMode != 'f' && gMode != 'h' && gMode != 'H') BarOpen('f');
    SetTK(true);
    CStr("TK", gFind);
    SetFieldText(gFindTE, gFind);
    Focus(kFocusPage);                   /* keep writing; Cmd-G steps */
    Ed_SetHighlight(gFind);
    Go(1, false);
    Bar_Draw();
}

void Bar_OpenFind(void)
{
    if (gMode == 'h' || gMode == 'H') { Focus(kFocusFind); RedrawFields(); return; }
    if (gMode == 'f') { Focus(kFocusFind); RedrawFields(); return; }
    BarOpen('f');
}

void Bar_Close(void)
{
    Rect r;
    if (!gMode) return;
    SetPort(gWin);
    SetRect(&r, 0, 0, gWin->portRect.right, Bar_Height());
    EraseRect(&r);                       /* nothing else paints the top row */
    if (gMode == 'h' || gMode == 'H') Ed_ViewEnd();   /* back to the live text */
    gMode = 0;
    Focus(kFocusPage);
    SetTK(false);
    Ed_SetHighlight(NULL);
    Ed_SetTopInset(0);                   /* redraws the page */
    Chrome_Draw();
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
Boolean Bar_View(short i)
{
    gVersN = JR_Versions(gVers, kMaxVers);
    if (!gVersN) { SysBeep(1); return false; }
    if (i < 0 || i >= gVersN) i = gVersN - 1;
    if (gMode == 'f') { gMode = 0; Ed_SetTopInset(0); }
    if (!ShowVersion(i)) return false;
    BarOpen('h');
    Chrome_HideForView();                /* no word count, clock or save dot */
    Focus(kFocusPage);                   /* reading first; Cmd-F to search */
    Bar_Draw();
    return true;
}

/* Help: a read-only page made from the command table (about.c). */
Boolean Bar_Help(void)
{
    Ptr t;
    long len;
    if (gMode == 'H') return true;
    if (gMode == 'f') { gMode = 0; Ed_SetTopInset(0); }
    if (!Help_Build(&t, &len)) { SysBeep(1); return false; }
    if (!Ed_ViewText(t, len, false)) { DisposePtr(t); SysBeep(1); return false; }
    DisposePtr(t);
    BarOpen('H');
    Chrome_HideForView();                /* no word count or clock on Help */
    gFind[0] = 0;
    SetFieldText(gFindTE, gFind);
    Ed_SetHighlight(gFind);
    Focus(kFocusPage);
    Bar_Draw();
    return true;
}

void Bar_Step(short dir)                 /* -1 older, 1 newer */
{
    if (gMode != 'h') { SysBeep(1); return; }
    ShowVersion(gVersAt + dir);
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
        if (gMode == 'f') Focus(gFocus == kFocusFind ? kFocusRepl : kFocusFind);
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
    if (gMode == 'f' && PtInRect(pt, &gReplR)) {
        if (gFocus != kFocusRepl) Focus(kFocusRepl);
        SetPort(gWin);
        TEClick(pt, shift, gReplTE);
        return true;
    }
    if (0) ;
    else if (PtInRect(pt, &gPrevR) || (pt.h >= gPrevR.left - 4 && pt.h < gPrevR.right + 4
             && pt.v >= gPrevR.top - 4 && pt.v < gPrevR.bottom + 4)) Go(-1, false);
    else if (pt.h >= gNextR.left - 4 && pt.h < gNextR.right + 4
             && pt.v >= gNextR.top - 4 && pt.v < gNextR.bottom + 4) Go(1, false);
    else if (gMode == 'f' && PtInRect(pt, &gReplB)) Bar_Replace(false);
    else if (gMode == 'f' && PtInRect(pt, &gAllB)) Bar_Replace(true);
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
