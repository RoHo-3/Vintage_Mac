/*
 * Celebrations (DESIGN.md: Focus, Celebrations).
 *
 * When a Focus goal is met, or a Stats for Writers milestone is reached,
 * a small bell sounds and a 96-pixel square plays a short animation in a
 * corner of the page away from the line being typed, then goes. Nothing
 * waits for it: each frame is drawn from the app's idle loop between
 * keystrokes, into an off-screen square copied onto the page in one step,
 * and the bell plays on its own sound channel. Settings > Celebrations:
 * Quiet turns the sound and the square off (the footer still says it).
 *
 * ADDING AN ANIMATION
 *   1. Write a function  static void A_Name(short f)  that draws frame f
 *      (0 .. frames-1) of a 96 x 96 square into the current port. The
 *      square is erased and framed before each call; Words(y) draws the
 *      occasion's two lines ("Goal met!" / "500 new words") at y.
 *   2. Add a line to kAnims: its name (shown in the Celebration Gallery),
 *      the number of frames, ticks per frame (60 ticks = 1 second; 7 is
 *      about 8 frames a second), and which occasions it suits: kGoal (a
 *      Focus goal), kMilestone (a Stats milestone), or both.
 *   That's all: the deck, the gallery and the timing pick it up.
 *
 * THE DECK
 *   Goals draw from a shuffled deck of the kGoal animations, so none
 *   repeats until all have played; its order and place are kept in the
 *   preferences between launches. Milestones do the same with theirs.
 */
#include "celebrate.h"
#include "editor.h"
#include "findbar.h"
#include "files.h"
#include <Quickdraw.h>
#include <Fonts.h>
#include <Memory.h>
#include <Resources.h>
#include <Sound.h>
#include <OSUtils.h>
#include <ToolUtils.h>

#include "typewriter.inc"

#define kSq     96
#define kRowB   12                       /* bytes per row of the square */
#define kHold   60                       /* the last frame stays a second */

enum { kGoal = 1, kMilestone = 2 };

typedef struct {
    const char *name;
    short frames, ticks;
    char  flags;
    void  (*draw)(short f);
} Anim;

static WindowPtr gWin;
static GrafPort  gPort;                  /* the off-screen square */
static Boolean   gPortOK;
static short     gAnim = -1, gFrame;
static unsigned long gNext, gEnd;
static Rect      gAt;                    /* where it is on the page */
static Str63     gLine1, gLine2;
static SndChannelPtr gChan;
static Handle    gDing;

/* ---- drawing helpers ------------------------------------------------- */

static void Words(short y)
{
    short w;
    Rect r;
    TextFont(3); TextSize(9);
    TextFace(bold);
    w = StringWidth(gLine1);
    SetRect(&r, (kSq - w) / 2 - 3, y - 9, (kSq + w) / 2 + 3, y + 14);
    if (gLine2[0]) {
        short w2;
        TextFace(0);
        w2 = StringWidth(gLine2);
        if (w2 > w) SetRect(&r, (kSq - w2) / 2 - 3, y - 9, (kSq + w2) / 2 + 3, y + 14);
        TextFace(bold);
    }
    EraseRect(&r);                       /* words stay readable over sparks */
    MoveTo((kSq - w) / 2, y);
    DrawString(gLine1);
    TextFace(0);
    if (gLine2[0]) {
        MoveTo((kSq - StringWidth(gLine2)) / 2, y + 11);
        DrawString(gLine2);
    }
}

static void Icon32(const unsigned char *bits, short x, short y)
{
    BitMap b;
    Rect d;
    b.baseAddr = (Ptr)bits;
    b.rowBytes = 4;
    SetRect(&b.bounds, 0, 0, 32, 32);
    SetRect(&d, x, y, x + 32, y + 32);
    CopyBits(&b, &qd.thePort->portBits, &b.bounds, &d, srcOr, NULL);
}

static void Dot(short x, short y)
{
    MoveTo(x, y);
    LineTo(x, y);
}

/* 12 directions, x100 (cos, sin) */
static const short kCos[12] = { 100, 87, 50, 0, -50, -87, -100, -87, -50, 0, 50, 87 };
static const short kSin[12] = { 0, 50, 87, 100, 87, 50, 0, -50, -87, -100, -87, -50 };

static void Burst(short cx, short cy, short r, Boolean sparks)
{
    short k;
    for (k = 0; k < 12; k++) {
        short x1 = cx + kCos[k] * r / 100, y1 = cy + kSin[k] * r / 100;
        if (sparks) {
            Dot(x1, y1);
            Dot(cx + kCos[k] * r * 6 / 1000, cy + kSin[k] * r * 6 / 1000);
        } else {
            MoveTo(cx + kCos[k] * r * 45 / 10000, cy + kSin[k] * r * 45 / 10000);
            LineTo(x1, y1);
        }
    }
}

/* ---- the animations (see ADDING AN ANIMATION above) ------------------- */

/* Paper out of the typewriter: a sheet feeds up, two lines appear on it. */
static void A_Paper(short f)
{
    short rise = f < 12 ? f * 7 / 2 : 40;
    Rect r;
    if (rise) {
        SetRect(&r, 41, 67 - rise, 55, 68);
        EraseRect(&r);
        FrameRect(&r);
        if (rise >= 24) {
            MoveTo(44, 71 - rise); LineTo(52, 71 - rise);
            MoveTo(44, 74 - rise); LineTo(50, 74 - rise);
        }
    }
    Icon32(kTypewriter, 32, 58);
    if (f >= 13) Words(12);
}

/* Fireworks: two rockets rise and burst, the rays break into falling
   sparks, a third burst brings the words. Our own drawing. */
static void A_Fireworks(short f)
{
    if (f < 6) { MoveTo(30, 90 - f * 9); LineTo(30, 84 - f * 9); }
    else if (f < 12) Burst(30, 36, 4 + (f - 6) * 3, false);
    else Burst(30, 36 + (f - 12) * 2, 22, true);
    if (f >= 3 && f < 9) { MoveTo(66, 90 - (f - 3) * 9); LineTo(66, 84 - (f - 3) * 9); }
    else if (f >= 9 && f < 15) Burst(66, 30, 4 + (f - 9) * 3, false);
    else if (f >= 15) Burst(66, 30 + (f - 15) * 2, 22, true);
    if (f >= 12 && f < 18) Burst(48, 22, 4 + (f - 12) * 2, false);
    if (f >= 16) Words(78);
}

/* Confetti of tiny pages drifting down past the words. */
static void A_Confetti(short f)
{
    static const signed char kX[18] = { 8, 20, 33, 47, 60, 74, 86, 14, 27, 40, 54, 67, 80, 10, 37, 51, 71, 88 };
    static const signed char kY[18] = { -10, -40, -22, -55, -5, -33, -48, -70, -15, -62, -28, -80, -2, -90, -44, -75, -58, -18 };
    short k;
    Rect r;
    for (k = 0; k < 18; k++) {
        short x = kX[k], y = kY[k] + f * 5;
        if (y < 2 || y > 90) continue;
        if (k % 3 == 0) { SetRect(&r, x, y, x + 4, y + 5); FrameRect(&r); }
        else if (k % 3 == 1) { MoveTo(x, y); LineTo(x + 3, y + 2); }
        else { Dot(x, y); Dot(x + 1, y + 1); }
    }
    if (f >= 8) Words(44);
}

static const Anim kAnims[] = {
    { "Paper out of the typewriter", 20, 7, kGoal,              A_Paper },
    { "Fireworks",                   22, 7, kGoal | kMilestone, A_Fireworks },
    { "Confetti of pages",           20, 7, kGoal,              A_Confetti },
};
#define kAnimN ((short)(sizeof kAnims / sizeof kAnims[0]))

short       Cel_Count(void) { return kAnimN; }
const char *Cel_Name(short i) { return (i >= 0 && i < kAnimN) ? kAnims[i].name : ""; }

/* ---- the square on the page ------------------------------------------ */

void Cel_Init(WindowPtr w)
{
    Ptr bits = NewPtr((long)kRowB * kSq);
    gWin = w;
    if (!bits) return;
    OpenPort(&gPort);
    gPort.portBits.baseAddr = bits;
    gPort.portBits.rowBytes = kRowB;
    SetRect(&gPort.portBits.bounds, 0, 0, kSq, kSq);
    SetPortBits(&gPort.portBits);
    PortSize(kSq, kSq);
    RectRgn(gPort.visRgn, &gPort.portBits.bounds);
    ClipRect(&gPort.portBits.bounds);
    gPortOK = true;
    SetPort(gWin);
}

Boolean Cel_Active(void) { return gAnim >= 0; }

static void DrawFrame(void)
{
    Rect r;
    GrafPtr old;
    GetPort(&old);
    SetPort(&gPort);
    EraseRect(&gPort.portRect);
    PenNormal();
    kAnims[gAnim].draw(gFrame);
    PenNormal();
    FrameRect(&gPort.portRect);
    SetPort(gWin);
    r = gAt;
    r.right = r.left + kSq;
    r.bottom = r.top + kSq;
    CopyBits(&gPort.portBits, &gWin->portBits, &gPort.portBits.bounds, &r, srcCopy, NULL);
    SetRect(&r, gAt.left + 3, gAt.top + kSq, gAt.left + kSq + 3, gAt.top + kSq + 3);
    PaintRect(&r);                       /* shadow */
    SetRect(&r, gAt.left + kSq, gAt.top + 3, gAt.left + kSq + 3, gAt.top + kSq);
    PaintRect(&r);
    SetPort(old);
}

void Cel_Stop(void)
{
    Rect r;
    if (gAnim < 0) return;
    gAnim = -1;
    SetPort(gWin);
    SetRect(&r, gAt.left, gAt.top, gAt.left + kSq + 3, gAt.top + kSq + 3);
    InvalRect(&r);                       /* the page underneath comes back */
}

/* Bottom right, or top right if the line being typed is low on the page. */
static void Place(void)
{
    Rect first, last;
    short top = Bar_Height() > 20 ? Bar_Height() + 6 : 26;
    short right = gWin->portRect.right - 10;
    Ed_SelectionBounds(&first, &last);
    if (last.top > (gWin->portRect.bottom) / 2)
        SetRect(&gAt, right - kSq, top, right, top + kSq);
    else
        SetRect(&gAt, right - kSq, gWin->portRect.bottom - 18 - kSq,
                right, gWin->portRect.bottom - 18);
}

static void Ding(void)
{
    if (!gDing) {
        gDing = GetResource('snd ', 128);
        if (!gDing) return;
        HNoPurge(gDing);
    }
    if (!gChan && SndNewChannel(&gChan, sampledSynth, 0x0080 /* mono */, NULL) != noErr) {
        gChan = NULL;
        return;
    }
    HLock(gDing);
    SndPlay(gChan, (void *)gDing, true);   /* async: typing goes on */
}

static void Start(short i)
{
    if (!gPortOK || i < 0 || i >= kAnimN || !gWin) return;
    if (gAnim >= 0) Cel_Stop();
    Place();
    gAnim = i;
    gFrame = 0;
    gNext = TickCount();
    gEnd = 0;
    DrawFrame();
}

void Cel_Idle(void)
{
    unsigned long now = TickCount();
    if (gAnim < 0 || now < gNext) return;
    if (gEnd) { if (now >= gEnd) Cel_Stop(); return; }
    gFrame++;
    if (gFrame >= kAnims[gAnim].frames) {
        gEnd = now + kHold;              /* hold the last frame, then go */
        return;
    }
    DrawFrame();
    gNext = now + kAnims[gAnim].ticks;
}

/* Redraw the square over a fresh page (update events). */
void Cel_Redraw(void)
{
    if (gAnim >= 0) DrawFrame();
}

/* ---- choosing ----------------------------------------------------------- */

static void CStr(const char *c, unsigned char *p)
{
    p[0] = 0;
    while (*c && p[0] < 60) p[++p[0]] = (unsigned char)*c++;
}

/* The next animation for an occasion, dealt from a shuffled deck kept in
   the preferences: none repeats until every one has played. */
static short Deal(char flag)
{
    Prefs p;
    short n = 0, i, j, k;
    short which[kAnimN];
    unsigned char *deck, *pos, *len;
    for (i = 0; i < kAnimN; i++)
        if (kAnims[i].flags & flag) which[n++] = i;
    if (!n) return 0;
    Prefs_Load(&p);
    deck = flag == kGoal ? p.celDeck : p.celDeckM;
    pos = flag == kGoal ? &p.celPos : &p.celPosM;
    len = flag == kGoal ? &p.celLen : &p.celLenM;
    if (*len != n || *pos >= n) {        /* first time, a new animation, or done */
        short last = (*len && *pos) ? deck[*len - 1] : -1;
        for (i = 0; i < n; i++) deck[i] = (unsigned char)which[i];
        for (i = n - 1; i > 0; i--) {    /* shuffle */
            j = (short)((unsigned short)Random() % (i + 1));
            k = deck[i]; deck[i] = deck[j]; deck[j] = (unsigned char)k;
        }
        if (n > 1 && deck[0] == last) { k = deck[0]; deck[0] = deck[1]; deck[1] = (unsigned char)k; }
        *len = (unsigned char)n;
        *pos = 0;
    }
    i = deck[(*pos)++];
    Prefs_Save(&p);
    return i;
}

Boolean Cel_Quiet(void)
{
    Prefs p;
    Prefs_Load(&p);
    return p.celQuiet != 0;
}

void Cel_SetQuiet(Boolean quiet)
{
    Prefs p;
    Prefs_Load(&p);
    p.celQuiet = quiet ? 1 : 0;
    Prefs_Save(&p);
}

void Cel_Goal(const unsigned char *detail)
{
    if (Cel_Quiet()) return;
    CStr("Goal met!", gLine1);
    BlockMove(detail, gLine2, detail[0] + 1);
    Ding();
    Start(Deal(kGoal));
}

void Cel_Milestone(const unsigned char *title)
{
    if (Cel_Quiet()) return;
    BlockMove(title, gLine1, title[0] + 1);
    CStr("Stats for Writers", gLine2);
    Ding();
    Start(Deal(kMilestone));
}

void Cel_Play(short i)                   /* the Celebration Gallery */
{
    CStr("Goal met!", gLine1);
    CStr("500 new words", gLine2);
    Ding();
    Start(i);
}
