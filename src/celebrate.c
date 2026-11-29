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
#include <TextUtils.h>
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
#define kHold   180                      /* the last frame stays 3 seconds */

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
static unsigned long gNext, gEnd, gLastEnd;   /* gLastEnd: when one last ended */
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
    TextFace(0);                         /* small and plain: the picture leads */
    w = StringWidth(gLine1);
    SetRect(&r, (kSq - w) / 2 - 3, y - 9, (kSq + w) / 2 + 3, y + 14);
    if (gLine2[0]) {
        short w2;
        w2 = StringWidth(gLine2);
        if (w2 > w) SetRect(&r, (kSq - w2) / 2 - 3, y - 9, (kSq + w2) / 2 + 3, y + 14);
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

/* ---- the fourteen added for 0.06 (Robert's picks) --------------------- */

static void Poly4(short x1, short y1, short x2, short y2, short x3, short y3,
                  short x4, short y4, Boolean fill)
{
    PolyHandle p = OpenPoly();
    MoveTo(x1, y1); LineTo(x2, y2); LineTo(x3, y3); LineTo(x4, y4); LineTo(x1, y1);
    ClosePoly();
    if (fill) PaintPoly(p); else FramePoly(p);
    KillPoly(p);
}

static void Star(short x, short y)       /* a small twinkle */
{
    MoveTo(x - 2, y); LineTo(x + 2, y);
    MoveTo(x, y - 2); LineTo(x, y + 2);
}

/* a gentle arc: 0..20 -> 0, rising to 1000 at 10, back to 0 (x1000) */
static short Arc(short f)
{
    static const short k[21] = { 0, 190, 360, 510, 640, 750, 840, 910, 960, 990,
                                 1000, 990, 960, 910, 840, 750, 640, 510, 360, 190, 0 };
    return k[f < 0 ? 0 : f > 20 ? 20 : f];
}

/* Carriage return: the carriage slides across, then the bell swings. */
static void A_Carriage(short f)
{
    short x = f < 12 ? 8 + f * 4 : 8;    /* slides right, then snaps back */
    Rect r;
    Icon32(kTypewriter, 32, 54);
    SetRect(&r, x, 46, x + 44, 52); FrameRect(&r);
    MoveTo(x - 4, 49); LineTo(x, 49);    /* the return lever */
    if (f >= 12) {                       /* the bell, swinging */
        short sw = (f & 1) ? 3 : -3;
        SetRect(&r, 74, 14, 86, 24); FrameOval(&r);
        MoveTo(80, 24); LineTo(80 + sw, 30);
        if (f < 16) { MoveTo(70, 12); LineTo(66, 8); MoveTo(90, 12); LineTo(94, 8); }
        Words(10);
    }
}

/* Typebars swing up one at a time and stamp D O N E. */
static void A_Typebars(short f)
{
    static const char kW[4] = { 'D', 'O', 'N', 'E' };
    short i;
    TextFont(3); TextSize(14); TextFace(bold);
    for (i = 0; i < 4; i++) {
        short at = 2 + i * 4, x = 16 + i * 18;
        if (f >= at && f < at + 2) { MoveTo(48, 86); LineTo(x + 5, 34); }   /* the bar */
        if (f >= at + 1) { MoveTo(x, 40); DrawChar(kW[i]); }
    }
    TextFace(0);
    MoveTo(20, 86); LineTo(76, 86);      /* the basket */
    if (f >= 19) Words(64);
}

/* A page folds itself into a plane and loops away, a dotted trail behind. */
static void A_Plane(short f)
{
    Rect r;
    if (f < 5) {                         /* folding: the page narrows to a dart */
        short w = 30 - f * 5;
        SetRect(&r, 48 - w / 2, 40, 48 + w / 2 + 6, 70); FrameRect(&r);
        MoveTo(48, 40); LineTo(48, 70);
    } else {
        short k, x = 6 + (f - 5) * 6, y = 60 - Arc((f - 5) * 2) / 30;
        for (k = 5; k < f; k++)          /* the trail */
            Dot(10 + (k - 5) * 6, 64 - Arc((k - 5) * 2) / 30);
        Poly4(x, y, x - 12, y - 5, x - 8, y, x - 12, y + 4, false);
        MoveTo(x - 8, y); LineTo(x, y);
    }
    if (f >= 14) Words(12);
}

/* A lighthouse on its rock: a striped tower, a lamp room under a little
   roof, and a beam that sweeps out over the sea, then the words. */
static void A_Lighthouse(short f)
{
    Rect r;
    short k, base = 84, top = 34;
    /* the sea and the rock */
    for (k = 0; k < 96; k += 6) { MoveTo(k, 88); LineTo(k + 3, 86); LineTo(k + 6, 88); }
    Poly4(6, 88, 12, 80, 34, 80, 40, 88, false);
    /* the tower, tapering, with two dark bands */
    Poly4(14, base - 4, 36, base - 4, 31, top + 12, 19, top + 12, false);
    Poly4(17, 66, 33, 66, 32, 58, 18, 58, true);
    Poly4(19, 48, 31, 48, 30, 42, 20, 42, true);
    /* the gallery, the lamp room and the roof */
    SetRect(&r, 16, top + 9, 34, top + 12); PaintRect(&r);
    SetRect(&r, 19, top, 31, top + 9); FrameRect(&r);
    SetRect(&r, 22, top + 2, 28, top + 7);
    if (f & 1) PaintRect(&r); else FrameRect(&r);       /* the lamp blinks */
    Poly4(17, top, 25, top - 7, 33, top, 17, top, true);
    MoveTo(25, top - 7); LineTo(25, top - 10);
    /* the beam: a wedge sweeping out over the sea, twice */
    if (f < 16) {
        short a = f % 8, y1 = 6 + a * 7;
        PenPat(&qd.gray);
        Poly4(28, top + 4, 94, y1, 94, y1 + 16, 28, top + 5, true);
        PenNormal();
        MoveTo(28, top + 4); LineTo(94, y1);
        MoveTo(28, top + 5); LineTo(94, y1 + 16);
    }
    if (f >= 14) Words(18);
}

/* Loose pages stack, a cover closes over them, a little thump. */
static void A_Book(short f)
{
    Rect r;
    short k, n = f < 8 ? f : 8;
    for (k = 0; k < n; k++) {            /* the stack builds */
        SetRect(&r, 26 + (k & 1), 72 - k * 2, 66 + (k & 1), 76 - k * 2);
        EraseRect(&r); FrameRect(&r);
    }
    if (f >= 9 && f < 15) {              /* the cover swings down */
        short h = 40 - (f - 9) * 7;
        Poly4(26, 58, 66, 58, 66 + h / 4, 58 - h, 26 + h / 4, 58 - h, false);
    }
    if (f >= 15) {                       /* closed */
        SetRect(&r, 24, 52, 70, 60); PaintRect(&r);
        SetRect(&r, 24, 52, 28, 76); PaintRect(&r);
        if (f < 18) { MoveTo(18, 70); LineTo(14, 70); MoveTo(76, 70); LineTo(80, 70); }
        Words(14);
    }
}

/* A quill signs a looping flourish. */
static void A_Quill(short f)
{
    static const signed char kX[20] = { 10,16,22,28,32,30,26,28,36,44,50,52,48,46,54,62,70,76,80,86 };
    static const signed char kY[20] = { 70,66,64,66,72,78,72,64,62,66,72,78,72,64,62,66,72,74,70,66 };
    short k, n = f < 20 ? f : 19;
    Rect r;
    MoveTo(kX[0], kY[0]);
    for (k = 1; k <= n; k++) LineTo(kX[k], kY[k]);
    /* the quill at the pen's point: a shaft and a feather */
    MoveTo(kX[n], kY[n]); LineTo(kX[n] + 14, kY[n] - 24);
    SetRect(&r, kX[n] + 8, kY[n] - 30, kX[n] + 18, kY[n] - 14); FrameOval(&r);
    if (f >= 14) Words(18);
}

/* A drop falls into an inkwell and splashes up into stars. */
static void A_Ink(short f)
{
    Rect r;
    short k;
    SetRect(&r, 36, 72, 60, 88); FrameRect(&r);       /* the well */
    SetRect(&r, 40, 66, 56, 74); FrameOval(&r);
    if (f < 7) { SetRect(&r, 46, 8 + f * 8, 50, 13 + f * 8); PaintOval(&r); }
    else if (f < 10) for (k = 0; k < 6; k++) Dot(40 + k * 3, 64 - (f - 7) * 3 - (k & 1) * 2);
    else for (k = 0; k < 5; k++)
        Star(20 + k * 14, 60 - (f - 10) * 4 - (k % 3) * 6);
    if (f >= 14) Words(14);
}

/* Stars appear one by one and join into a check mark. */
static void A_Stars(short f)
{
    static const signed char kX[7] = { 16, 26, 36, 50, 62, 74, 84 };
    static const signed char kY[7] = { 46, 56, 66, 54, 40, 26, 14 };
    short k, n = f / 2 + 1;
    if (n > 7) n = 7;
    for (k = 0; k < n; k++) {
        Star(kX[k], kY[k]);
        if ((f + k) % 3 == 0) Dot(kX[k] + 3, kY[k] - 3);      /* twinkle */
    }
    if (f >= 14) {
        PenPat(&qd.gray);
        MoveTo(kX[0], kY[0]);
        for (k = 1; k < 7; k++) LineTo(kX[k], kY[k]);
        PenNormal();
    }
    if (f >= 15) Words(80);
}

/* A crumpled page arcs into a wastebasket. Swish. */
static void A_Shot(short f)
{
    Rect r;
    Poly4(66, 64, 88, 64, 85, 90, 69, 90, false);            /* the basket */
    MoveTo(71, 70); LineTo(72, 88); MoveTo(77, 70); LineTo(77, 88); MoveTo(83, 70); LineTo(82, 88);
    if (f < 13) {
        short x = 8 + f * 5, y = 70 - Arc(f * 20 / 13) / 18;
        SetRect(&r, x - 4, y - 4, x + 4, y + 4); FrameOval(&r);
        MoveTo(x - 2, y - 1); LineTo(x + 2, y + 1);           /* creases */
    } else if (f < 16) {
        MoveTo(62, 60); LineTo(58, 56); MoveTo(92, 60); LineTo(95, 56);   /* swish */
    }
    if (f >= 14) Words(16);
}

/* A small rocket lifts off on a dotted trail. */
static void A_Rocket(short f)
{
    short y = 70 - (f * f) / 6, k;
    Rect r;
    if (y > -24) {
        Poly4(48, y - 14, 53, y - 6, 53, y + 10, 43, y + 10, false);
        Poly4(48, y - 14, 43, y - 6, 43, y + 10, 43, y + 10, false);
        MoveTo(43, y + 10); LineTo(39, y + 14); MoveTo(53, y + 10); LineTo(57, y + 14);
        SetRect(&r, 46, y - 2, 50, y + 2); FrameOval(&r);
        for (k = y + 16; k < 92; k += 4) Dot(48 + ((k / 4) & 1), k);
    }
    MoveTo(30, 92); LineTo(66, 92);
    if (f >= 12) Words(40);
}

/* A paper crane flaps twice and glides across. */
static void A_Crane(short f)
{
    short x = 4 + f * 4, y = 46 - (f % 6 == 0 ? 2 : 0);
    Boolean up = (f / 2) % 2 == 0 && f < 12;
    Poly4(x, y, x + 14, y - 2, x + 22, y + 4, x + 8, y + 6, false);      /* body */
    MoveTo(x + 22, y + 4); LineTo(x + 28, y - 4);                         /* neck */
    MoveTo(x, y); LineTo(x - 4, y - 6);                                   /* tail */
    if (up) Poly4(x + 8, y, x + 12, y - 16, x + 18, y - 14, x + 14, y, false);
    else Poly4(x + 8, y + 4, x + 12, y + 18, x + 18, y + 16, x + 14, y + 4, false);
    if (f >= 12) Words(80);
}

/* A ribbon banner unrolls from the middle, the words on it. */
static void A_Banner(short f)
{
    short w = f < 10 ? f * 4 : 40;
    Rect r;
    SetRect(&r, 48 - w, 38, 48 + w, 60); FrameRect(&r);
    Poly4(48 - w, 44, 48 - w - 10, 44, 48 - w - 6, 52, 48 - w - 10, 60, false);
    Poly4(48 + w, 44, 48 + w + 10, 44, 48 + w + 6, 52, 48 + w + 10, 60, false);
    if (f >= 10) Words(48);
}

/* A walker climbs to the peak and plants a flag. */
static void A_Summit(short f)
{
    short k, x, y;
    Poly4(6, 90, 50, 20, 94, 90, 6, 90, false);              /* the mountain */
    for (k = 0; k < 3; k++) { MoveTo(42 + k * 6, 30 + k * 4); LineTo(46 + k * 6, 30 + k * 4); }
    if (f <= 10) { x = 14 + f * 34 / 10; y = 78 - f * 54 / 10; }
    else { x = 46; y = 24; }
    MoveTo(x, y - 10); LineTo(x, y - 3);                     /* the walker */
    MoveTo(x, y - 3); LineTo(x - 2, y); MoveTo(x, y - 3); LineTo(x + 2, y);
    MoveTo(x - 3, y - 8); LineTo(x + 3, y - 8);
    if (f >= 11) {
        short top = 22 - (f - 11 > 4 ? 4 : f - 11) * 3;     /* the pole rises */
        MoveTo(52, 22); LineTo(52, top);
        if (f >= 15) {
            if (f & 1) Poly4(52, top, 64, top + 3, 52, top + 6, 52, top + 6, true);
            else Poly4(52, top, 62, top + 1, 64, top + 5, 52, top + 6, true);
        }
    }
    if (f >= 15) Words(70);
}

/* Snow swirls round a little house in a globe, then settles. */
static void A_Globe(short f)
{
    static const signed char kA[10] = { 0, 3, 6, 9, 1, 4, 7, 10, 2, 8 };
    static const signed char kR[10] = { 22, 14, 26, 18, 10, 24, 16, 20, 12, 25 };
    Rect r;
    short k;
    SetRect(&r, 18, 6, 78, 66); FrameOval(&r);
    SetRect(&r, 26, 64, 70, 72); FrameRect(&r);              /* the base */
    Poly4(40, 50, 56, 50, 56, 60, 40, 60, false);            /* the house */
    Poly4(38, 50, 48, 42, 58, 50, 38, 50, false);
    for (k = 0; k < 10; k++) {
        short d = (kA[k] + f) % 12, x, y;
        if (f < 12) {
            x = 48 + kCos[d] * kR[k] / 100;
            y = 36 + kSin[d] * kR[k] / 100;
        } else {
            x = 48 + kCos[kA[k]] * kR[k] / 100;
            y = 36 + kSin[kA[k]] * kR[k] / 100 + (f - 12) * 2;
            if (y > 60) y = 60;
        }
        Dot(x, y);
    }
    if (f >= 14) Words(80);
}

static const Anim kAnims[] = {
    { "Paper out of the typewriter", 20, 7, kGoal,              A_Paper },
    { "Fireworks",                   22, 7, kGoal | kMilestone, A_Fireworks },
    { "Confetti of pages",           20, 7, kGoal,              A_Confetti },
    { "Carriage return",             20, 7, kGoal,              A_Carriage },
    { "Typebars strike DONE",        22, 7, kGoal,              A_Typebars },
    { "Paper airplane",              20, 7, kGoal,              A_Plane },
    { "Lighthouse",                  22, 7, kGoal | kMilestone, A_Lighthouse },
    { "Pages become a book",         20, 7, kGoal,              A_Book },
    { "Quill flourish",              20, 7, kGoal,              A_Quill },
    { "Ink stars",                   20, 7, kGoal,              A_Ink },
    { "Constellation",               20, 5, kGoal | kMilestone, A_Stars },   /* (25% quicker) */
    { "Crumpled-paper shot",         20, 7, kGoal,              A_Shot },
    { "Rocket",                      22, 7, kGoal | kMilestone, A_Rocket },
    { "Paper crane",                 20, 7, kGoal,              A_Crane },
    { "Ribbon banner",               18, 7, kGoal | kMilestone, A_Banner },
    { "Summit flag",                 22, 7, kGoal | kMilestone, A_Summit },
    { "Snow globe",                  22, 7, kGoal,              A_Globe },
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

/* While it plays, the window's clip leaves the square (and its shadow)
   out, so the page's own redraws while typing can't paint over it. */
static void Fence(Boolean on)
{
    RgnHandle all, sq;
    Rect r;
    SetPort(gWin);
    if (!on) { ClipRect(&gWin->portRect); return; }
    all = NewRgn();
    sq = NewRgn();
    if (!all || !sq) { if (all) DisposeRgn(all); if (sq) DisposeRgn(sq); return; }
    RectRgn(all, &gWin->portRect);
    SetRect(&r, gAt.left, gAt.top, gAt.left + kSq + 3, gAt.top + kSq + 3);
    RectRgn(sq, &r);
    DiffRgn(all, sq, all);
    SetClip(all);
    DisposeRgn(all);
    DisposeRgn(sq);
}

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
    ClipRect(&gWin->portRect);           /* the square itself may draw here */
    r = gAt;
    r.right = r.left + kSq;
    r.bottom = r.top + kSq;
    CopyBits(&gPort.portBits, &gWin->portBits, &gPort.portBits.bounds, &r, srcCopy, NULL);
    SetRect(&r, gAt.left + 3, gAt.top + kSq, gAt.left + kSq + 3, gAt.top + kSq + 3);
    PaintRect(&r);                       /* shadow */
    SetRect(&r, gAt.left + kSq, gAt.top + 3, gAt.left + kSq + 3, gAt.top + kSq);
    PaintRect(&r);
    Fence(true);                         /* and nothing else may */
    SetPort(old);
}

void Cel_Stop(void)
{
    Rect r;
    if (gAnim < 0) return;
    gAnim = -1;
    gLastEnd = TickCount();
    Fence(false);                        /* the page may draw there again */
    SetPort(gWin);
    SetRect(&r, gAt.left, gAt.top, gAt.left + kSq + 3, gAt.top + kSq + 3);
    InvalRect(&r);                       /* the page underneath comes back */
}

/* Bottom right, above the footer; at the top right only if the bottom
   would cover the line being typed. */
static void Place(void)
{
    Rect first, last;
    short top = Bar_Height() > 20 ? Bar_Height() + 6 : 26;
    short right = gWin->portRect.right - 10;
    SetRect(&gAt, right - kSq, gWin->portRect.bottom - 18 - kSq,
            right, gWin->portRect.bottom - 18);
    Ed_SelectionBounds(&first, &last);
    if (last.bottom > gAt.top && last.top < gAt.bottom && last.right > gAt.left - 4)
        SetRect(&gAt, right - kSq, top, right, top + kSq);
}

/* What the bell last did, for the test gallery's top line:
   0 not tried, 1 played, else what stopped it. */
static short gDingNote;
static OSErr gDingErr;

static void Ding(void)
{
    OSErr e;
    if (!gDing) {
        gDing = GetResource('snd ', 128);
        if (!gDing) { gDingNote = 2; gDingErr = ResError(); SysBeep(1); return; }
        HNoPurge(gDing);
    }
    if (!gChan && (e = SndNewChannel(&gChan, sampledSynth, 0x0080 /* mono */, NULL)) != noErr) {
        gChan = NULL;
        gDingNote = 3; gDingErr = e;
        SysBeep(1);
        return;
    }
    HLock(gDing);
    e = SndPlay(gChan, (void *)gDing, true);   /* async: typing goes on */
    if (e != noErr) { gDingNote = 4; gDingErr = e; SysBeep(1); return; }
    gDingNote = 1;
}

/* "bell: played" / "bell: no sound resource (-192)" ... */
void Cel_BellNote(unsigned char *out)
{
    static const char *what[] = { "not tried yet", "played", "no resource",
                                  "no channel", "refused" };   /* fits a Str31 row */
    const char *w = what[gDingNote];
    short n = 0;
    const char *pre = "Bell: ";
    while (*pre) out[++n] = *pre++;
    while (*w) out[++n] = *w++;
    if (gDingNote >= 2) {
        Str15 num;
        short k;
        NumToString(gDingErr, num);
        out[++n] = ' '; out[++n] = '(';
        for (k = 1; k <= num[0]; k++) out[++n] = num[k];
        out[++n] = ')';
    }
    out[0] = (unsigned char)n;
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
static Prefs gPrefs;                     /* (not on the stack: it's large) */

static short Deal(char flag)
{
    Prefs *pp = &gPrefs;
#define p (*pp)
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
#undef p
}

Boolean Cel_Quiet(void)
{
    Prefs_Load(&gPrefs);
    return gPrefs.celQuiet != 0;
}

void Cel_SetQuiet(Boolean quiet)
{
    Prefs_Load(&gPrefs);
    gPrefs.celQuiet = quiet ? 1 : 0;
    Prefs_Save(&gPrefs);
}

void Cel_Goal(const unsigned char *detail)
{
    if (Cel_Quiet()) return;
    CStr("Goal met!", gLine1);
    BlockMove(detail, gLine2, detail[0] + 1);
    Ding();
    Start(Deal(kGoal));
}

/* True for a short while after a celebration: a milestone the same
   moment unlocked lights the Stats dot instead of a second show. */
Boolean Cel_JustPlayed(void)
{
    return gAnim >= 0 || (gLastEnd && TickCount() - gLastEnd < 10L * 60);
}

void Cel_Milestone(const unsigned char *title)
{
    if (Cel_Quiet() || Cel_JustPlayed()) return;
    BlockMove(title, gLine1, title[0] + 1);
    CStr("Stats for Writers", gLine2);
    Ding();
    Start(Deal(kMilestone));
}

void Cel_Play(short i)                   /* the Celebration Gallery */
{
    if (i < 0) { Ding(); return; }       /* "Bell only": the sound on its own */
    CStr("Goal met!", gLine1);
    CStr("500 new words", gLine2);
    Start(i);                            /* silent: picture and sound apart */
}
