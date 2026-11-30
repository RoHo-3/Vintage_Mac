#include "chrome.h"
#include "findbar.h"
#include "celebrate.h"
#include "stats.h"
#include "textbuf.h"

#include <Fonts.h>
#include <TextUtils.h>
#include <Menus.h>
#include <Events.h>
#include <OSUtils.h>

#define kPauseTicks   120                /* 2 s without typing */
#define kGeneva       3
#define kLeft         46
#define kColumnRight  (46 + 420)

/* low-memory globals for hiding the menu bar */
#define LM_MBarHeight (*(volatile short *)0x0BAA)
#define LM_GrayRgn    (*(RgnHandle *)0x09EE)

static WindowPtr gWin;
static Boolean   gShown;                 /* footer */
static Boolean   gStripShown;            /* top strip */
static Boolean   gHold;
static Boolean   gShowWords = true, gShowClock = true;   /* Settings */
                  /* the Library is up: draw nothing */
static unsigned long gStripUntil;       /* shown briefly (a document opened): hide then */
static Point     gLastMouse;
static unsigned long gClockStart, gLastKey;   /* gClockStart 0: not started */
#define Elapsed() (gClockStart ? (long)((TickCount() - gClockStart) / 60) : 0L)
static long      gShownSeconds = -1;
static long      gWords = -1;             /* -1: needs counting */
/* Focus goal (ROADMAP, with the Focus Timer): N minutes or N new words
   this session. Shown in the footer beside the count and the clock; met
   at the next pause (nothing interrupts mid-sentence), with one small
   celebration, then cleared. Words carry across documents opened since
   the goal was set: gGoalPrior holds what earlier documents added. */
static char      gGoalKind;               /* 0 none, 'm' minutes, 'w' words */
static long      gGoalTarget, gGoalBase, gGoalPrior, gLastCount;
static unsigned long gGoalStart;          /* 0: set, waiting for the first keystroke */
static unsigned long gRollStart;          /* the goal met: the footer's roll began */
static Boolean   gCountValid;             /* gLastCount is this document's count */
static long      gLive;                   /* words finished since the last full count */
static Boolean   gLiveOK = true;          /* (a Delete: wait for the next count) */
static Boolean   gInWord, gPartCounted;   /* typing a word; it was in the last count */
static Boolean   gCelebrateDue;           /* met: celebrate once the footer is drawn */
static GrafPort  gFootPort;               /* the footer, composed off-screen */
static Boolean   gFootOK;
static short     gRollShown = -1;         /* the roll's phase last drawn */
static short     gSaveState = kSaveUnsaved;
static Str63     gTitle;

static short     gSavedMBarHeight;
static RgnHandle gMBarRgn;
static Boolean   gMenuHidden;

/* ---- menu bar ---------------------------------------------------------- */

void Chrome_HideMenuBar(void)
{
    Rect r;
#if defined(DIAG_NO_MENUHIDE) || defined(DIAG_MINIMAL)
    return;
#endif
    if (gMenuHidden) return;
    gSavedMBarHeight = LM_MBarHeight;
    if (!gMBarRgn) gMBarRgn = NewRgn();
    r = qd.screenBits.bounds;
    r.bottom = r.top + gSavedMBarHeight;
    RectRgn(gMBarRgn, &r);
    UnionRgn(LM_GrayRgn, gMBarRgn, LM_GrayRgn);   /* windows may draw there */
    LM_MBarHeight = 0;
    gMenuHidden = true;
}

void Chrome_ShowMenuBar(void)
{
    if (!gMenuHidden) return;
    LM_MBarHeight = gSavedMBarHeight;
    DiffRgn(LM_GrayRgn, gMBarRgn, LM_GrayRgn);
    gMenuHidden = false;
    DrawMenuBar();
}

/* ---- pieces ------------------------------------------------------------ */

static long CountWords(void)
{
    long len = TB_Len(), p, n = 0;
    Boolean in = false;
    unsigned char c;
    for (p = 0; p < len; p++) {
        c = TB_Char(p);
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
            || (c >= '0' && c <= '9') || c >= 0x80 || c == '\'') {
            if (!in) { n++; in = true; }
        } else
            in = false;
    }
    return n;
}

/* Append decimal n to a Pascal string, with thousands separators. */
static void AppendNum(unsigned char *s, long n, Boolean commas)
{
    char d[12];
    short k = 0, i;
    do { d[k++] = (char)('0' + n % 10); n /= 10; } while (n);
    for (i = k - 1; i >= 0; i--) {
        s[++s[0]] = (unsigned char)d[i];
        if (commas && i > 0 && i % 3 == 0)
            s[++s[0]] = ',';
    }
}

static void AppendStr(unsigned char *s, const char *t)
{
    while (*t) s[++s[0]] = (unsigned char)*t++;
}

static void UIFont(short font, short size, Style face)
{
    TextFont(font);
    TextSize(size);
    TextFace(face);
}

static unsigned char gMessage[100];      /* shown in place of the title */

static void DrawStrip(void)
{
    Rect r;
    short i, w;
    if (Bar_IsOpen()) return;            /* the find bar has the top */
    SetRect(&r, 0, 0, gWin->portRect.right, kStripH);
    EraseRect(&r);
    MoveTo(0, kStripH - 1);
    LineTo(gWin->portRect.right, kStripH - 1);
    for (i = 0; i < 3; i++) {            /* hamburger: three 12x2 bars */
        SetRect(&r, 8, 5 + i * 4, 20, 7 + i * 4);
        PaintRect(&r);
    }
    if (gMessage[0] && TickCount() < gStripUntil) {   /* a passing note */
        UIFont(3, 9, 0);                  /* Geneva 9: long lines fit */
        w = StringWidth(gMessage);
        MoveTo((gWin->portRect.right - w) / 2, 13);
        DrawString(gMessage);
        return;
    }
    UIFont(systemFont, 12, bold);
    w = StringWidth(gTitle);
    MoveTo((gWin->portRect.right - w) / 2, 14);
    DrawString(gTitle);
}

static void DrawStatus(void);

const unsigned char *Chrome_Title(void) { return gTitle; }

void Chrome_SetStatusParts(Boolean words, Boolean clock)
{
    gShowWords = words;
    gShowClock = clock;
    if (gShown && !gHold) { SetPort(gWin); DrawStatus(); }
}

/* A click in the shown strip: true if on the hamburger (opens the drawer). */
Boolean Chrome_HamburgerClick(Point pt)
{
    return gStripShown && !gHold && pt.v < kStripH && pt.h < 26;
}

static void DrawDot(void)
{
    Rect r;
    short x = kColumnRight - 6, y = gWin->portRect.bottom - kFooterH + 3;
    SetRect(&r, x - 1, y - 1, x + 7, y + 7);
    EraseRect(&r);
    SetRect(&r, x, y, x + 6, y + 6);
    if (gSaveState == kSaveSaved)
        PaintOval(&r);
    else if (gSaveState == kSaveSaving) {
        FillOval(&r, &qd.gray);          /* dithered: saving */
        FrameOval(&r);
    } else
        FrameOval(&r);                   /* empty ring: unsaved changes */
}

/* Pasted words are words already written (copied from another place):
   Stats for Writers credits them once, when they were typed, so a paste
   is taken off the next credit. (Focus goals still count the page.)
   Revisit if writers say otherwise. */
static long gPasted;

void Chrome_PastedText(const char *t, long n)
{
    long p, w = 0;
    Boolean in = false;
    unsigned char c;
    for (p = 0; p < n; p++) {            /* the same rule as CountWords */
        c = (unsigned char)t[p];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
            || (c >= '0' && c <= '9') || c >= 0x80 || c == '\'') {
            if (!in) { w++; in = true; }
        } else
            in = false;
    }
    gPasted += w;
}

/* New words since the last count go to Stats for Writers (less any that
   were pasted); then the count is the new base. */
/* The whole document counted: the live tally starts again from here (a
   word being typed right now is in this count already). */
static void Recount(void)
{
    gWords = CountWords();
    gLive = 0;
    gLiveOK = true;
    gPartCounted = gInWord;
}

/* While typing, between full counts: the last count plus the words
   finished since, so the footer keeps pace with the keys. */
static long LiveWords(void)
{
    if (gWords >= 0) return gWords;
    return gLastCount + gLive;           /* (unsure: held steady, not dropped) */
}

/* A keystroke that doesn't continue the run being typed (a selection
   replaced, the caret moved, Delete): the tally can't be trusted until
   the next full count. It holds its value; no goal is met on it. */
void Chrome_TallyUnsure(void)
{
    gLiveOK = false;
    gInWord = false;
}

static void Credit(void)
{
    if (gCountValid && gWords > gLastCount + gPasted)
        Stats_NoteWords(gWords - gLastCount - gPasted);
    gPasted = 0;
    gLastCount = gWords;
    gCountValid = true;
}

/* Typing right now (a key in the last half second): counting the whole
   document's words waits for a pause, so a long page on a Plus never lags
   behind the keys while the footer shows. */
static Boolean Typing(void)
{
    return TickCount() - gLastKey < 30;
}

static long GoalDone(void)
{
    static long last;
    long d;
    if (!gGoalStart) return 0;           /* nothing typed since it was set */
    if (gGoalKind == 'm')
        return (long)((TickCount() - gGoalStart) / 3600);
    if (gWords < 0 && !Typing()) Recount();
    d = gGoalPrior + LiveWords() - gGoalBase;   /* typing: keeps pace */
    if (gWords < 0 && !gLiveOK && d >= gGoalTarget)
        d = gGoalTarget - 1;             /* unsure: met only on a full count */
    last = d < 0 ? 0 : d;
    return last;
}

/* The goal is met (at a pause): the bell and the square (celebrate.c,
   unless Quiet), and the footer's goal rolls over to "Congratulations, you
   met your goal", then reads "Goal met: ..." until writing resumes. */
static void GoalText(unsigned char *s, Boolean met)
{
    s[0] = 0;
    if (!met && gGoalKind == 'm') {      /* minutes count down: "0:42 left" */
        long left = gGoalTarget * 60L;
        if (gGoalStart) left -= (long)((TickCount() - gGoalStart) / 60);
        if (left < 0) left = 0;
        AppendNum(s, left / 60, false);
        AppendStr(s, ":");
        if (left % 60 < 10) AppendStr(s, "0");
        AppendNum(s, left % 60, false);
        AppendStr(s, gGoalStart ? " left" : " left, from your first word");
        return;
    }
    if (met) AppendStr(s, "Goal met: ");
    else { AppendNum(s, GoalDone(), true); AppendStr(s, " of "); }
    AppendNum(s, gGoalTarget, true);
    AppendStr(s, gGoalKind == 'w' ? " new words" : (gGoalTarget == 1 ? " minute" : " min"));
}

static void Celebrate(void)
{
    unsigned char d[48];
    d[0] = 0;
    AppendNum(d, gGoalTarget, true);
    AppendStr(d, gGoalKind == 'w' ? " new words" : (gGoalTarget == 1 ? " minute" : " minutes"));
    Cel_Goal(d);                         /* first: a milestone this unlocks */
    Stats_GoalMet();                     /* then waits quietly in Stats */
}

#define kRollTicks 24                    /* the roll: 12 px, a pixel per 2 ticks */
#define kCongratsTicks 240               /* then "Congratulations..." 4 s */
#define kMetTicks 240                    /* then "Goal met: ..." 4 s, and it clears */

static void DrawStatus(void)
{
    Rect r;
    Str63 s;
    long secs = Elapsed();               /* starts with the first keystroke */
    short top = gWin->portRect.bottom - kFooterH;

    long words;
    if (gWords < 0 && !(Typing() && gCountValid))
        Recount();
    words = LiveWords();                 /* typing: keeps pace */
    s[0] = 0;
    if (gShowWords) {
        AppendNum(s, words, true);
        AppendStr(s, words == 1 ? " word" : " words");
        if (gShowClock) AppendStr(s, " / ");
    }
    if (gShowClock) {
        if (secs >= 3600) {
            AppendNum(s, secs / 3600, false);
            AppendStr(s, ":");
            if ((secs / 60) % 60 < 10) AppendStr(s, "0");
        }
        AppendNum(s, (secs / 60) % 60, false);
        AppendStr(s, ":");
        if (secs % 60 < 10) AppendStr(s, "0");
        AppendNum(s, secs % 60, false);
    }

    if (gWords >= 0) Credit();           /* Stats for Writers (a fresh count) */

    if (gFootOK) SetPort(&gFootPort);    /* composed off-screen, copied in one
                                            step: the row never flickers */
    SetRect(&r, 0, top - 3, kColumnRight - 10, gWin->portRect.bottom);
    EraseRect(&r);                       /* (and the goal's line above) */
    UIFont(kGeneva, 9, 0);
    MoveTo(kLeft, gWin->portRect.bottom - 3);
    DrawString(s);
    gShownSeconds = secs;
    if (gGoalKind) {                     /* centred, apart from the totals */
        Str63 g, h;
        short y = gWin->portRect.bottom - 3, mid = gWin->portRect.right / 2, x;
        long done = GoalDone(), num, den;
        if (!gRollStart && done >= gGoalTarget) {   /* met: the roll starts now, */
            gRollStart = TickCount();    /* the bell and square once this is drawn */
            gCelebrateDue = true;
        }
        /* the line above the footer: dotted, filling solid as it goes */
        if (gGoalKind == 'm' && gGoalStart) { num = (long)(TickCount() - gGoalStart); den = gGoalTarget * 3600L; }
        else { num = done; den = gGoalTarget; }
        if (gRollStart || num > den) num = den;
        x = den > 0 ? (short)((long)(kColumnRight - 10) * num / den) : 0;
        if (x > 0) { MoveTo(0, top - 2); LineTo(x - 1, top - 2); }
        for (; x < kColumnRight - 10; x++) if (!(x & 3)) { MoveTo(x, top - 2); LineTo(x, top - 2); }
        if (!gRollStart) {
            GoalText(g, false);
            MoveTo(mid - StringWidth(g) / 2, y);
            DrawString(g);
        } else {
            unsigned long t = TickCount() - gRollStart;
            Rect clip;
            short off;
            h[0] = 0;
            AppendStr(h, "Congratulations, you met your goal");
            if (t >= kRollTicks + kCongratsTicks) {
                GoalText(g, true);       /* stays until writing resumes */
                MoveTo(mid - StringWidth(g) / 2, y);
                DrawString(g);
            } else if (t >= kRollTicks) {
                MoveTo(mid - StringWidth(h) / 2, y);
                DrawString(h);
            } else {                     /* rolling: old line up and out */
                RgnHandle was = NewRgn();
                off = (short)(t / 2);
                if (was) GetClip(was);   /* (a celebration may be fenced off) */
                SetRect(&clip, 0, top, gWin->portRect.right, gWin->portRect.bottom);
                ClipRect(&clip);
                gRollStart = 0;          /* (the count, as it was) */
                GoalText(g, false);
                gRollStart = TickCount() - t;
                MoveTo(mid - StringWidth(g) / 2, y - off);
                DrawString(g);
                MoveTo(mid - StringWidth(h) / 2, y + 12 - off);
                DrawString(h);
                if (was) { SetClip(was); DisposeRgn(was); }
                else ClipRect(&qd.thePort->portRect);
            }
        }
    }
    if (gFootOK) {
        SetPort(gWin);
        SetRect(&r, 0, top - 3, kColumnRight - 10, gWin->portRect.bottom);
        CopyBits(&gFootPort.portBits, &gWin->portBits, &r, &r, srcCopy, NULL);
    }
}

/* ---- public ------------------------------------------------------------ */

/* The footer row and the goal's line above it, off-screen, in the
   window's own coordinates (about 900 bytes). */
static void MakeFootPort(void)
{
    short top = gWin->portRect.bottom - kFooterH - 3;
    short w = kColumnRight - 10, rb = ((w + 15) / 16) * 2;
    Ptr bits = NewPtr((long)rb * (kFooterH + 3));
    if (!bits) return;
    OpenPort(&gFootPort);
    gFootPort.portBits.baseAddr = bits;
    gFootPort.portBits.rowBytes = rb;
    SetRect(&gFootPort.portBits.bounds, 0, top, rb * 8, gWin->portRect.bottom);
    gFootPort.portRect = gFootPort.portBits.bounds;
    RectRgn(gFootPort.visRgn, &gFootPort.portRect);
    ClipRect(&gFootPort.portRect);
    gFootOK = true;
    SetPort(gWin);
}

void Chrome_Init(WindowPtr w)
{
    gWin = w;
    MakeFootPort();
    gClockStart = 0;
    gLastKey = TickCount();
    GetMouse(&gLastMouse);
    gTitle[0] = 0;
    AppendStr(gTitle, "Untitled");
}

void Chrome_Hold(Boolean hold)
{
    gHold = hold;
    if (hold) gShown = gStripShown = false;   /* the Library covers them */
}

void Chrome_Draw(void)
{
    if (!gWin || gHold) return;
    SetPort(gWin);
    if (gStripShown) DrawStrip();
    if (gShown) { DrawStatus(); DrawDot(); }
}

/* The footer (words / clock / save dot) appears when the writer pauses or
   moves the mouse. The top strip (hamburger, title) appears only while the
   mouse is in it: a pause alone never brings it up. */
static void ShowFooter(void)
{
#if defined(DIAG_NO_CHROME) || defined(DIAG_MINIMAL)
    return;
#endif
    if (gShown || !gWin || gHold || Bar_IsOpen()) return;   /* (not under the find bar's window) */
    gShown = true;
    SetPort(gWin);
    DrawStatus();
    DrawDot();
}

static void EraseStrip(void)
{
    Rect r;
    if (Bar_IsOpen()) return;
    SetPort(gWin);
    SetRect(&r, 0, 0, gWin->portRect.right, kStripH);
    EraseRect(&r);
}

static void SetStrip(Boolean on)
{
#if defined(DIAG_NO_CHROME) || defined(DIAG_MINIMAL)
    return;
#endif
    if (on == gStripShown || !gWin) return;
    gStripShown = on;
    if (gHold) return;                   /* the Library owns the screen */
    if (on) { SetPort(gWin); DrawStrip(); }
    else EraseStrip();
}

/* Cmd-S: show the footer so the save dot is seen doing its work. */
void Chrome_ShowSaveDot(void)
{
    ShowFooter();
}

/* A document just opened: show its name for a moment (~2 s). */
/* A note in the title strip for a few seconds (the Option-launch timing). */
void Chrome_ShowMessage(const unsigned char *msg, short seconds)
{
    short i;
    if (!gWin) return;
    for (i = 0; i <= msg[0] && i < 99; i++) gMessage[i] = msg[i];
    gStripUntil = TickCount() + 60L * seconds;   /* before drawing: the strip
                                                    checks it */
    gStripShown = false;
    SetStrip(true);
    GetMouse(&gLastMouse);
}

void Chrome_ShowTitleBriefly(void)
{
    if (!gWin) return;
    gStripShown = false;
    SetStrip(true);
    GetMouse(&gLastMouse);               /* don't count this as a mouse move */
    gStripUntil = TickCount() + 120;
}

/* A character was typed: the first one starts the session clock (arrows,
   Delete and Cmd-keys don't). */
void Chrome_CharTyped(unsigned char ch)
{
    Boolean w;
    if (ch == 0x08 || ch == 0x7F) {      /* Delete: the tally waits for a count */
        Chrome_TallyUnsure();
        return;                          /* (and doesn't start the clock) */
    }
    w = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z')
             || (ch >= '0' && ch <= '9') || ch >= 0x80 || ch == '\'';
    if (w) gInWord = true;               /* (the same rule as CountWords) */
    else if (gInWord) {                  /* a word just finished */
        gInWord = false;
        if (gPartCounted) gPartCounted = false;   /* already in the count */
        else {
            gLive++;
            if (gShown && !gHold && gWin) {      /* show it now, not at the */
                SetPort(gWin);                   /* next tick of the clock */
                DrawStatus();
            }
        }
    }
    if (gClockStart == 0)
        gClockStart = TickCount();
    if (gGoalKind && !gGoalStart) {      /* a Focus goal starts with writing too */
        gGoalStart = TickCount();
        Recount();           /* before this character goes in */
        gPartCounted = false;            /* (so this word isn't in it) */
        Credit();
        gGoalBase = gWords;
        gGoalPrior = 0;
    }
}

static void HideFooter(void)
{
    Rect r;
    if (!gShown) return;
    gShown = false;
    SetPort(gWin);
    SetRect(&r, 0, gWin->portRect.bottom - kFooterH - 3,
            gWin->portRect.right, gWin->portRect.bottom);
    EraseRect(&r);
}

void Chrome_HideForView(void)
{
    if (gWin && !gHold) HideFooter();
}

void Chrome_KeyPressed(void)
{
    gLastKey = TickCount();
    if (!gWin || gHold) return;
    gStripUntil = 0;
    SetStrip(false);
    if (gGoalKind) return;               /* a goal set: the footer stays up */
    HideFooter();
}

/* Hover to open the drawer (an experiment; one commit to revert): the
   pointer resting on the hamburger for a fifth of a second opens it. Passing
   through, or flinging the mouse into the corner, doesn't. */
#define kHoverTicks 12
static unsigned long gHoverSince;         /* 0: not over the hamburger */
static Boolean gHoverFired, gHoverWant;

/* Resting on the hamburger, the timer is running: the event loop should
   look again soon rather than sleep a quarter second. */
Boolean Chrome_FooterShown(void) { return gShown; }

Boolean Chrome_Hovering(void)
{
    return gHoverSince != 0 && !gHoverFired;
}

/* Something just closed under the pointer (a window's close box is where
   the drawer's button is): the hover waits until the pointer leaves the
   corner and comes back. */
void Chrome_DisarmHover(void)
{
    gHoverSince = TickCount();
    gHoverFired = true;
    gHoverWant = false;
}

Boolean Chrome_TakeHoverOpen(void)
{
    Boolean w = gHoverWant;
    gHoverWant = false;
    return w;
}

void Chrome_Idle(void)
{
    Point m;
    Boolean moved;
    if (!gWin) return;
    SetPort(gWin);
    GetMouse(&m);
    moved = m.h != gLastMouse.h || m.v != gLastMouse.v;
    if (gStripShown && !gHold && m.v >= 0 && m.v < kStripH && m.h >= 0 && m.h < 26) {
        if (!gHoverSince) gHoverSince = TickCount();
        else if (!gHoverFired && TickCount() - gHoverSince >= kHoverTicks
                 && !Button()) {         /* (a press is the click's to handle) */
            gHoverFired = true;
            gHoverWant = true;
        }
    } else {
        gHoverSince = 0;
        gHoverFired = false;
    }
    if (gStripUntil && TickCount() >= gStripUntil) {
        gStripUntil = 0;                 /* the title has been seen */
        gMessage[0] = 0;                 /* and any passing note */
        if (!(m.v >= 0 && m.v < kStripH)) SetStrip(false);
    }
    if (moved) {
        gLastMouse = m;
        ShowFooter();
        if (!gStripUntil) SetStrip(m.v >= 0 && m.v < kStripH);
    } else if (TickCount() - gLastKey >= kPauseTicks)
        ShowFooter();                    /* the writer paused */
    Stats_Tick(gLastKey);
    if (TickCount() - gLastKey >= kPauseTicks) Stats_Pause();
    if (gRollStart && TickCount() - gRollStart >= kRollTicks + kCongratsTicks + kMetTicks) {
        gRollStart = 0;                  /* the goal's moment is over */
        gGoalKind = 0;
        if (Typing()) HideFooter();      /* back to the quiet page */
        else if (gShown) { SetPort(gWin); DrawStatus(); }
    }
    if (gGoalKind && !gRollStart && gGoalStart) {   /* met: now, not at a pause */
        Boolean met = gGoalKind == 'm'
            ? TickCount() - gGoalStart >= (unsigned long)gGoalTarget * 3600UL
            : GoalDone() >= gGoalTarget;
        if (met) {
            if (gShown) DrawStatus();    /* (DrawStatus celebrates) */
            else ShowFooter();           /* the footer comes up for it */
        }
    }
    if (gShown) {                        /* the clock ticks; the roll steps only
                                            while rolling, then once per phase */
        short phase = -1;
        Boolean draw = Elapsed() != gShownSeconds;
        if (gRollStart) {
            unsigned long t = TickCount() - gRollStart;
            phase = t < kRollTicks ? 0 : t < kRollTicks + kCongratsTicks ? 1 : 2;
            if (phase != gRollShown) draw = true;
            if (phase == 0) {
                static unsigned long lastRoll;
                if (TickCount() - lastRoll >= 2) { lastRoll = TickCount(); draw = true; }
            }
        }
        if (draw) {
            SetPort(gWin);
            DrawStatus();
            gRollShown = phase;
        }
    }
    if (gCelebrateDue) {                 /* the footer is drawn: now the bell */
        gCelebrateDue = false;           /* and the square, outside any drawing */
        Celebrate();
    }
}

void Chrome_SetTitle(const unsigned char *t)
{
    short i, n = t[0];
    if (n > 3 && t[n - 2] == '.' && t[n - 1] == 'm' && t[n] == 'd')
        n -= 3;                          /* "Day Two.md" → "Day Two" */
    if (n > 63) n = 63;                  /* gTitle is a Str63 */
    for (i = 1; i <= n; i++) gTitle[i] = t[i];
    gTitle[0] = (unsigned char)n;
    if (gStripShown && !gHold) { SetPort(gWin); DrawStrip(); }
}

void Chrome_SetSaveState(short state)
{
    if (state == gSaveState) return;
    gSaveState = state;
    if (gShown && !gHold) { SetPort(gWin); DrawDot(); }
}

void Chrome_TextChanged(void)
{
    gWords = -1;
    if (gSaveState != kSaveUnsaved)
        Chrome_SetSaveState(kSaveUnsaved);
}

unsigned long Chrome_ClockStart(void) { return gClockStart; }
void Chrome_SetClockStart(unsigned long t) { gClockStart = t; }

void Chrome_ResetClock(void)
{
    gClockStart = 0;                     /* the next keystroke starts it */
    Stats_DocumentChanging();            /* the last document's share, written */
    if (gGoalKind == 'w')                /* another document: keep what the */
        gGoalPrior += gLastCount - gGoalBase;   /* last one added, start anew */
    Recount();
    gLastCount = gWords;                 /* its words aren't new words */
    gCountValid = true;
    if (gGoalKind == 'w') gGoalBase = gWords;
}

void Chrome_SetGoal(char kind, long target)
{
    gGoalKind = target > 0 ? kind : 0;
    gGoalTarget = target;
    gRollStart = 0;
    gGoalStart = 0;                      /* the first keystroke starts it */
    gGoalPrior = 0;
    if (gWords < 0) Recount();
    Credit();
    gGoalBase = gWords;
    if (gGoalKind && gWin && !gHold) ShowFooter();   /* up while a goal runs */
    if (gShown && !gHold && gWin) { SetPort(gWin); DrawStatus(); }
}

char Chrome_GoalKind(void) { return gGoalKind; }
long Chrome_GoalTarget(void) { return gGoalTarget; }

/* A save: the text is final for now, so count it (cheap beside the
   write), keeping a word goal right if another document opens next. */
void Chrome_NoteWords(void)
{
    if (gWords < 0) Recount();
    Credit();
}
