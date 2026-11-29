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
 *      occasion's two lines ("You did it!" / "Goal reached.") at y.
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
#include <Files.h>
#include <Devices.h>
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

static void PrefsIn(void);              /* (below, with the decks) */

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
        short x = kX[k], y = kY[k] + f * 6, ground = 90 - (k % 4);   /* a loose pile */
        Boolean down = y >= ground;
        if (down) y = ground;
        else x += ((f + k) & 2) ? 1 : -1;    /* flutter on the way */
        if (y < 2) continue;
        if (k % 3 == 0) {                /* a little page; lies flat when down */
            if (down) SetRect(&r, x, y + 2, x + 5, y + 4); else SetRect(&r, x, y, x + 4, y + 5);
            FrameRect(&r);
        } else if (k % 3 == 1) { MoveTo(x, y); LineTo(x + 3, down ? y : y + 2); }
        else { Dot(x, y); Dot(x + 1, down ? y : y + 1); }
    }
    if (f >= 30) Words(44);              /* when it has all come down */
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


/* A small rocket lifts off on a dotted trail. */
static void PolyN(const short *p, short n, char mode);

static void A_Rocket(short f)
{
    short y = 70 - (f * f) / 6, k;
    Rect r;
    if (f >= 12) Words(40);              /* under the rocket, not over it */
    if (y > -24) {
        static short p[10];
        p[0] = 48; p[1] = y - 14; p[2] = 53; p[3] = y - 6; p[4] = 53; p[5] = y + 10;
        p[6] = 43; p[7] = y + 10; p[8] = 43; p[9] = y - 6;
        PolyN(p, 5, 'e');                /* solid: the words don't show through */
        MoveTo(43, y + 10); LineTo(39, y + 14); MoveTo(53, y + 10); LineTo(57, y + 14);
        SetRect(&r, 46, y - 2, 50, y + 2); FrameOval(&r);
        for (k = y + 16; k < 92; k += 4)
            if (f < 12 || k < 30 || k > 56)   /* (not through the words) */
                Dot(48 + ((k / 4) & 1), k);
    }
    MoveTo(30, 92); LineTo(66, 92);
}





/* A polygon from a list of points: 'f' frame, 'p' paint (pen pattern),
   'e' erase then frame (covers what's behind it). */
static void PolyN(const short *p, short n, char mode)
{
    short k;
    PolyHandle h = OpenPoly();
    MoveTo(p[0], p[1]);
    for (k = 1; k < n; k++) LineTo(p[2 * k], p[2 * k + 1]);
    LineTo(p[0], p[1]);
    ClosePoly();
    if (mode == 'p') PaintPoly(h);
    else { if (mode == 'e') ErasePoly(h); FramePoly(h); }
    KillPoly(h);
}

/* Carriage return: one typewriter, the carriage riding on top of it. The
   carriage steps left as a line is typed, the bell rings near the end,
   the lever throws it back and the paper feeds up a line. */
static void A_Carriage(short f)
{
    static const short kBody[8] = { 20, 60, 76, 60, 84, 84, 12, 84 };
    short cx, k, line = f < 10 ? f : 10, fed = f >= 11 ? 4 : 0;
    Rect r;
    cx = f < 10 ? 29 - f * 3 / 2 : 29;   /* steps left while typing; thrown back */
    if (f == 10) cx = 21;                /* (mid-throw) */
    /* the paper, in the carriage: earlier lines, the line being typed */
    SetRect(&r, cx + 16, 28, cx + 44, 54); EraseRect(&r); FrameRect(&r);
    for (k = 0; k < 2; k++) {
        short y = 38 + k * 4 - fed;
        MoveTo(cx + 19, y); LineTo(cx + 19 + (k ? 18 : 22), y);
    }
    if (fed) { MoveTo(cx + 19, 42); LineTo(cx + 34, 42); }   /* the finished line */
    else if (line > 0) { MoveTo(cx + 19, 46); LineTo(cx + 19 + line * 3 / 2, 46); }
    /* the carriage: the platen roller and its knobs, the return lever */
    SetRect(&r, cx, 52, cx + 60, 60); EraseRect(&r); FrameRoundRect(&r, 8, 8);
    SetRect(&r, cx - 3, 53, cx, 59); PaintRect(&r);
    SetRect(&r, cx + 60, 53, cx + 63, 59); PaintRect(&r);
    MoveTo(cx - 2, 54); LineTo(cx - 9, 46);
    SetRect(&r, cx - 12, 43, cx - 7, 47); PaintRect(&r);
    /* the body, under the carriage: keys, and the base */
    PolyN(kBody, 4, 'e');
    for (k = 0; k < 9; k++) {
        SetRect(&r, 22 + k * 6, 66, 25 + k * 6, 68); PaintRect(&r);
        SetRect(&r, 19 + k * 7, 72, 22 + k * 7, 74); PaintRect(&r);
    }
    SetRect(&r, 34, 78, 62, 80); PaintRect(&r);   /* the space bar */
    SetRect(&r, 10, 84, 86, 88); PaintRect(&r);
    if (f >= 8 && f < 12) {              /* the bell, near the line's end */
        MoveTo(80, 56); LineTo(84, 52);
        MoveTo(82, 58); LineTo(87, 57);
        MoveTo(78, 54); LineTo(80, 49);
    }
    if (f >= 12) Words(12);
}

/* Typebars: from the basket at the front of the machine, one key's bar
   swings up at a time, its type slug strikes, and D O N E appears. */
static void A_Typebars(short f)
{
    static const char kW[4] = { 'D', 'O', 'N', 'E' };
    static const signed char kRimX[9] = { 77, 72, 66, 57, 48, 39, 30, 24, 19 };
    static const signed char kRimY[9] = { 74, 83, 89, 94, 95, 94, 89, 83, 74 };
    static const signed char kInX[9] = { 61, 59, 56, 52, 48, 44, 40, 37, 35 };
    static const signed char kInY[9] = { 70, 74, 77, 79, 80, 79, 77, 74, 70 };
    static const signed char kPick[4] = { 7, 5, 3, 1 };   /* each letter's bar */
    short i, k;
    Rect r;
    /* the basket: a half bowl of bars resting on their pivots, all
       pointing in toward where they strike */
    SetRect(&r, 18, 36, 78, 96);
    PenPat(&qd.ltGray); PaintArc(&r, 90, 180); PenNormal();
    FrameArc(&r, 90, 180);
    MoveTo(18, 66); LineTo(77, 66);
    for (k = 0; k < 9; k++) {
        Boolean out = false;
        for (i = 0; i < 4; i++)          /* (a bar that's up isn't resting) */
            if (kPick[i] == k && f >= 2 + i * 4 && f < 4 + i * 4) out = true;
        if (out) continue;
        MoveTo(kRimX[k], kRimY[k]); LineTo(kInX[k], kInY[k]);
        SetRect(&r, kInX[k] - 1, kInY[k] - 1, kInX[k] + 2, kInY[k] + 2); PaintRect(&r);
    }
    TextFont(3); TextSize(14); TextFace(bold);
    MoveTo(10, 32); LineTo(86, 32);      /* the paper's line */
    for (i = 0; i < 4; i++) {
        short at = 2 + i * 4, x = 16 + i * 18;
        short b = kPick[i];
        if (f >= at && f < at + 2) {     /* the bar swings up, its slug strikes */
            MoveTo(kRimX[b], kRimY[b]); LineTo(x + 5, 30);
            SetRect(&r, x + 2, 24, x + 9, 31); PaintRect(&r);
        } else if (f >= at + 2) { MoveTo(x, 28); DrawChar(kW[i]); }
    }
    TextFace(0);
    if (f >= 19) Words(48);
}

/* A sheet folds in half, a corner folds down, then the point; it flies
   off in a loop, a dotted trail behind. */
static void A_Plane(short f)
{
    Rect r;
    if (f < 2) {                         /* the sheet */
        SetRect(&r, 34, 34, 62, 72); FrameRect(&r);
    } else if (f < 4) {                  /* in half: the crease on the left */
        SetRect(&r, 41, 34, 55, 72); FrameRect(&r);
        MoveTo(42, 35); LineTo(42, 71);
    } else if (f < 6) {                  /* a corner folds down: a triangle */
        static const short kHalf[8] = { 41, 34, 55, 48, 55, 72, 41, 72 };
        static const short kFlap[6] = { 41, 34, 55, 48, 41, 48 };
        PolyN(kHalf, 4, 'f');
        PenPat(&qd.ltGray); PolyN(kFlap, 3, 'p'); PenNormal();   /* the flap, */
        PolyN(kFlap, 3, 'f');            /* folded over the sheet */
    } else if (f < 7) {                  /* and again: the dart */
        static const short kDart[8] = { 66, 52, 30, 42, 40, 52, 30, 60 };
        PolyN(kDart, 4, 'f');            /* the dart, turned to fly */
        MoveTo(40, 52); LineTo(66, 52);
    } else {
        short k, x = 6 + (f - 7) * 7, y = 60 - Arc((f - 7) * 20 / 12) / 30;
        for (k = 7; k < f; k++)          /* the trail */
            Dot(10 + (k - 7) * 7, 64 - Arc((k - 7) * 20 / 12) / 30);
        Poly4(x, y, x - 14, y - 6, x - 9, y, x - 14, y + 4, false);
        MoveTo(x - 9, y); LineTo(x, y);
    }
    if (f >= 15) Words(12);
}

/* Loose pages stack up on the back board; the spine and front board fold
   round them: a book, the same board top and bottom. */
static void A_Book(short f)
{
    Rect r;
    short k, n = f < 9 ? f : 9;
    SetRect(&r, 24, 76, 72, 80); PaintRect(&r);   /* the back board */
    for (k = 0; k < n; k++) {            /* the pages build */
        short y = 73 - k * 2 - (k ? 1 : 0);
        SetRect(&r, 26 + (k == n - 1 && f < 9 ? 2 : 0), y, 70, y + 3);
        EraseRect(&r); FrameRect(&r);
    }
    if (f >= 9) {                        /* the spine */
        SetRect(&r, 20, 52, 24, 80); PaintRect(&r);
    }
    if (f >= 9 && f < 14) {              /* the front board swings over */
        static const short kDx[5] = { 0, 16, 30, 40, 46 }, kDy[5] = { 46, 42, 32, 18, 8 };
        short i = f - 9;
        static short p[8];
        p[0] = 22; p[1] = 52; p[2] = 22 + kDx[i]; p[3] = 52 - kDy[i];
        p[4] = 22 + kDx[i] + 3; p[5] = 52 - kDy[i] + 3; p[6] = 25; p[7] = 55;
        PolyN(p, 4, 'p');
    }
    if (f >= 14) {                       /* closed: a C round the pages */
        SetRect(&r, 20, 52, 72, 56); PaintRect(&r);
        if (f < 17) { MoveTo(14, 66); LineTo(10, 66); MoveTo(78, 66); LineTo(82, 66); }
        Words(16);
    }
}

/* A quill writes "the end" in a joined hand, then crosses the t. */
static const signed char kEndX[] = {
    8,12,14,14,16,19,  21,24,22,20,20,20,23,26,26,28,  31,34,32,29,30,33,36,  -1,
    44,48,46,43,44,47,50,  52,53,53,56,58,58,60,  66,62,60,62,66,67,68,68,70,73,  -1,
    10,18 };
static const signed char kEndY[] = {
    70,64,54,70,72,70,  60,54,52,56,72,66,63,64,72,72,  68,65,63,66,71,72,70,  -1,
    68,65,63,66,71,72,70,  64,72,66,63,65,72,72,  64,64,68,72,70,64,52,70,72,70,  -1,
    60,60 };
#define kEndN ((short)sizeof kEndX)

static void A_Quill(short f)
{
    short k, n = f < 15 ? (short)(((long)f * kEndN + 14) / 15) : kEndN, last = 0;
    Rect r;
    Boolean up = true;
    for (k = 0; k < n; k++) {
        if (kEndX[k] < 0) { up = true; continue; }
        if (up) MoveTo(kEndX[k], kEndY[k]); else LineTo(kEndX[k], kEndY[k]);
        up = false;
        last = k;
    }
    if (f < 16) {                        /* the quill at the point */
        static short p[8];
        short x = kEndX[last], y = kEndY[last];
        MoveTo(x, y); LineTo(x + 16, y - 26);
        p[0] = x + 8; p[1] = y - 12; p[2] = x + 13; p[3] = y - 34;
        p[4] = x + 22; p[5] = y - 30; p[6] = x + 14; p[7] = y - 14;
        PolyN(p, 4, 'f');
    }
    if (f >= 16) Words(24);
}

/* A drop falls into an inkwell; the ink springs up and opens into stars
   that rise and spread like a fountain. */
static void Sparkle(short x, short y, Boolean big)
{
    MoveTo(x - 3, y); LineTo(x + 3, y);
    MoveTo(x, y - 3); LineTo(x, y + 3);
    if (big) { MoveTo(x - 2, y - 2); LineTo(x + 2, y + 2); MoveTo(x - 2, y + 2); LineTo(x + 2, y - 2); }
}

static void A_Ink(short f)
{
    static const signed char kDx[6] = { -30, -18, -6, 6, 18, 30 };
    static const signed char kH[6] = { 12, 21, 26, 25, 20, 13 };
    Rect r;
    short k;
    /* the inkwell: a squat bottle, ink inside, a neck and lip */
    SetRect(&r, 28, 70, 68, 92); EraseRect(&r); FrameRoundRect(&r, 12, 12);
    SetRect(&r, 30, 80, 66, 90); PaintRoundRect(&r, 8, 8);
    SetRect(&r, 41, 64, 55, 71); EraseRect(&r); FrameRect(&r);
    SetRect(&r, 38, 61, 58, 65); EraseRect(&r); FrameRect(&r);
    if (f < 7) {                         /* the drop */
        SetRect(&r, 46, 4 + f * 8, 50, 10 + f * 8); PaintOval(&r);
    } else if (f < 9) {                  /* the splash, a little crown */
        MoveTo(44, 60); LineTo(41, 55); MoveTo(48, 60); LineTo(48, 54);
        MoveTo(52, 60); LineTo(55, 55);
    } else {                             /* stars fountain up and out */
        short t = f - 9;                 /* 0..10 */
        if (t > 8) t = 8;
        for (k = 0; k < 6; k++) {
            short x = 48 + kDx[k] * t / 8;
            short y = 58 - (kH[k] * (16 * t - t * t)) / 64;   /* up, easing */
            Sparkle(x, y, ((f + k) & 1) == 0);
        }
    }
    if (f >= 14) Words(14);
}

/* A crumpled page arcs into the wastebasket: the Mac's can, lid off. */
static void Ball(short x, short y, short f)
{
    static const signed char kRx[9] = { 7, 5, 0, -5, -7, -6, -1, 4, 7 };
    static const signed char kRy[9] = { 0, -5, -7, -5, 0, 5, 7, 5, 1 };
    static short p[18];
    short k, s = f % 9;
    for (k = 0; k < 9; k++) {            /* a lumpy outline that tumbles */
        short j = (k + s) % 9, w = (k & 1) ? 1 : 0;
        p[2 * k] = x + kRx[j] - (kRx[j] > 0 ? w : -w);
        p[2 * k + 1] = y + kRy[j] - (kRy[j] > 0 ? w : -w);
    }
    PolyN(p, 9, 'e');
    MoveTo(x - 3, y - 2); LineTo(x + 1, y);  /* creases */
    MoveTo(x, y + 3); LineTo(x + 3, y - 1);
}

static void A_Shot(short f)
{
    static const short kCan[8] = { 66, 62, 92, 62, 89, 92, 69, 92 };
    Rect r;
    short k;
    if (f < 14 && f >= 12) Ball(79, 58 + (f - 12) * 6, f);   /* dropping in */
    PolyN(kCan, 4, 'e');                 /* the can */
    SetRect(&r, 64, 59, 94, 63); EraseRect(&r); FrameRect(&r);   /* its rim */
    for (k = 0; k < 4; k++) {            /* the ribs */
        MoveTo(72 + k * 5, 66); LineTo(72 + k * 5 - (k < 2 ? 1 : 0), 88);
    }
    if (f < 12) {
        short x = 10 + f * 6, y = 72 - Arc(f * 20 / 12) / 20;
        Ball(x, y, f);
    } else if (f >= 14 && f < 17) {      /* swish */
        MoveTo(60, 54); LineTo(56, 50); MoveTo(98, 54); LineTo(95, 50);
        MoveTo(79, 52); LineTo(79, 47);
    }
    if (f >= 15) Words(16);
}

/* An origami crane, wings beating, crosses the square and glides. */
/* one shape, offset to the crane's place */
static void CraneShape(const signed char *pt, short n, short x, short y, char mode)
{
    static short p[12];
    short k;
    for (k = 0; k < n; k++) { p[2 * k] = x + pt[2 * k]; p[2 * k + 1] = y + pt[2 * k + 1]; }
    PolyN(p, n, mode);
}

static void A_Crane(short f)
{
    /* the classic folded crane, side on, facing right */
    static const signed char kBody[8] = { -16, 0, 0, -7, 16, 0, 0, 14 };   /* keel below */
    static const signed char kNeck[6] = { 4, 10, 28, -22, 13, 2 };
    static const signed char kTail[6] = { -4, 10, -28, -22, -13, 2 };
    static const signed char kWing[4][6] = {                 /* near wing */
        { -7, -4, 7, -4, -6, -36 },      /* up */
        { -8, -4, 8, -4, -26, -8 },      /* level, swept back */
        { -7, 3, 7, 3, -4, 28 },         /* down */
        { -8, -4, 8, -4, -26, -8 } };
    static const signed char kFar[4][6] = {                  /* far wing */
        { -5, -5, 8, -5, 3, -34 },
        { -5, -5, 8, -5, -18, -16 },
        { -5, 2, 8, 2, 6, 26 },
        { -5, -5, 8, -5, -18, -16 } };
    short x = -26 + f * 8,               /* in from the left, out the right */
           y = 50 + (f % 4 == 0 ? -3 : f % 4 == 2 ? 2 : 0);
    short w = f >= 13 ? 1 : f % 4;       /* beats, then glides level */
    PenPat(&qd.gray); CraneShape(kFar[w], 3, x, y, 'p'); PenNormal();
    CraneShape(kFar[w], 3, x, y, 'f');
    CraneShape(kTail, 3, x, y, 'e');
    CraneShape(kNeck, 3, x, y, 'e');
    MoveTo(x + 28, y - 22); LineTo(x + 33, y - 17);         /* the head, bent */
    CraneShape(kBody, 4, x, y, 'e');
    MoveTo(x - 16, y); LineTo(x + 16, y);                    /* its fold */
    CraneShape(kWing[w], 3, x, y, 'e');
    if (f >= 13) Words(84);
}

/* A ribbon banner unrolls from the middle: the band in front, a tail
   folded behind each end, notched like a ribbon's cut end. */
static void A_Banner(short f)
{
    short w = f < 9 ? 4 + f * 4 : 38;   /* wide enough for 13 characters */
    static short p[10];
    Rect r;
    short s;
    for (s = -1; s <= 1; s += 2) {       /* the tails, behind and lower */
        short e = 48 + s * w;            /* the band's end */
        p[0] = e - s * 8;  p[1] = 40;
        p[2] = e + s * 10; p[3] = 40;
        p[4] = e + s * 5;  p[5] = 53;    /* the notch, the cut end */
        p[6] = e + s * 10; p[7] = 66;
        p[8] = e - s * 8;  p[9] = 66;
        PolyN(p, 5, 'e');
        p[0] = e - s * 8; p[1] = 58; p[2] = e; p[3] = 58; p[4] = e - s * 8; p[5] = 66;
        PolyN(p, 3, 'p');                /* where it folds under: in shadow */
    }
    SetRect(&r, 48 - w, 28, 48 + w, 59); EraseRect(&r);
    if (f >= 9) Words(41);
    FrameRect(&r);                       /* over the words: the band unbroken */
}

/* A walker climbs the ridge to the snowy peak and plants a flag. */
static const short kMtn[22] = { 4, 90, 16, 70, 23, 74, 34, 52, 40, 56, 50, 22,
                                60, 46, 66, 42, 78, 64, 84, 60, 94, 90 };
static void A_Summit(short f)
{
    static const short kSnow[14] = { 44, 41, 50, 22, 58, 41, 55, 45, 52, 40, 48, 45, 46, 41 };
    static const short kRidge[10] = { 16, 70, 23, 74, 34, 52, 40, 56, 50, 22 };
    short x, y;
    PenPat(&qd.ltGray); PolyN(kMtn, 11, 'p'); PenNormal();   /* rock, */
    PolyN(kMtn, 11, 'f');
    PolyN(kSnow, 7, 'e');                /* and a white cap of snow */
    MoveTo(26, 82); LineTo(30, 76); MoveTo(70, 72); LineTo(74, 78);   /* rock */
    MoveTo(36, 66); LineTo(38, 62);
    if (f <= 10) {                       /* along the ridge, leg by leg */
        long t = (long)f * 4;            /* 0..40: four legs of 10 */
        short leg = (short)(t / 10), u = (short)(t % 10);
        if (leg > 3) { leg = 3; u = 10; }
        x = kRidge[2 * leg] + (kRidge[2 * leg + 2] - kRidge[2 * leg]) * u / 10;
        y = kRidge[2 * leg + 1] + (kRidge[2 * leg + 3] - kRidge[2 * leg + 1]) * u / 10;
    } else { x = 48; y = 24; }
    MoveTo(x, y - 10); LineTo(x, y - 3);  /* the walker */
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
    if (f >= 15) Words(76);
}

/* Snow swirls round a little house in a globe, then settles. */
static void A_Globe(short f)
{
    static const signed char kA[12] = { 0, 3, 6, 9, 1, 4, 7, 10, 2, 8, 5, 11 };
    static const signed char kR[12] = { 17, 11, 19, 14, 8, 18, 12, 15, 9, 19, 6, 13 };
    static const short kBase[8] = { 31, 51, 65, 51, 72, 68, 24, 68 };
    static const short kHouse[10] = { 41, 46, 41, 38, 48, 32, 55, 38, 55, 46 };
    Rect r;
    short k;
    SetRect(&r, 24, 6, 72, 54); FrameOval(&r);           /* the glass */
    MoveTo(30, 46); LineTo(66, 46);                      /* the snow on the floor */
    PolyN(kHouse, 5, 'f');                               /* the house */
    MoveTo(41, 38); LineTo(55, 38);
    SetRect(&r, 46, 41, 50, 46); FrameRect(&r);          /* its door */
    for (k = 0; k < 12; k++) {
        short d = (kA[k] + f) % 12, x, y;
        if (f < 12) {
            x = 48 + kCos[d] * kR[k] / 100;
            y = 28 + kSin[d] * kR[k] / 100;
        } else {
            x = 48 + kCos[kA[k]] * kR[k] / 100;
            y = 28 + kSin[kA[k]] * kR[k] / 100 + (f - 12) * 2;
            if (y > 45) y = 45;
        }
        if (x >= 41 && x <= 55 && y >= 32 && y < 46) continue;   /* not on the house */
        Dot(x, y);
    }
    PolyN(kBase, 4, 'e');                /* the base, the glass set into it */
    MoveTo(28, 57); LineTo(68, 57);
    if (f >= 14) Words(80);
}

static const Anim kAnims[] = {
    { "Paper out of the typewriter", 20, 7, kGoal,              A_Paper },
    { "Fireworks",                   22, 7, kGoal | kMilestone, A_Fireworks },
    { "Confetti of pages",           33, 7, kGoal,              A_Confetti },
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
    PrefsIn();                           /* now, not at the goal */
    gDing = GetResource('snd ', 128);    /* the bell, in memory (7.7 KB) */
    if (gDing) HNoPurge(gDing);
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

static void Ding(Boolean mayWait)
{
    OSErr e;
    if (!gDing) {
        gDing = GetResource('snd ', 128);
        if (!gDing) { gDingNote = 2; gDingErr = ResError(); return; }
        HNoPurge(gDing);
    }
    HLock(gDing);
    /* Never two sound channels at once: a compact Mac's Sound Manager has
       one sampled-sound voice, and a second channel on top of an open one
       crashes it (bus error, build 157). Any fallback closes ours first. */
    if (!gChan && (e = SndNewChannel(&gChan, sampledSynth, 0x0080 /* mono */, NULL)) != noErr) {
        gChan = NULL;                    /* no channel: play it the plain way, */
        gDingNote = 3; gDingErr = e;     /* as the Sound control panel does; */
        if (mayWait) SndPlay(NULL, (void *)gDing, false);   /* (it waits 0.7 s: */
        return;                          /* never while someone is typing) */
    }
    e = SndPlay(gChan, (void *)gDing, true);   /* async: typing goes on */
    if (e != noErr) {
        gDingNote = 4; gDingErr = e;
        SndDisposeChannel(gChan, true);  /* ours closed, then the plain way */
        gChan = NULL;
        if (mayWait) SndPlay(NULL, (void *)gDing, false);
        return;
    }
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
   the preferences: none repeats until every one has played. The decks
   and Quiet are read once and kept here; a goal met touches no disk (that
   was a hitch while typing). Changes are written at a pause (Cel_Flush),
   merged into the preferences as they are then, like Stats. */
static Prefs gPrefs;                     /* (not on the stack: it's large) */
static Boolean gPrefsIn, gPrefsDirty;

static void PrefsIn(void)
{
    if (gPrefsIn) return;
    Prefs_Load(&gPrefs);
    gPrefsIn = true;
}

void Cel_Flush(void)
{
    static Prefs p;
    if (!gPrefsDirty) return;
    Prefs_Load(&p);
    BlockMove(&gPrefs.celQuiet, &p.celQuiet,
              (char *)(gPrefs.celDeckM + sizeof gPrefs.celDeckM) - (char *)&gPrefs.celQuiet);
    Prefs_Save(&p);
    gPrefsDirty = false;
}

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
    PrefsIn();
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
    gPrefsDirty = true;                  /* written at the next pause */
    return i;
#undef p
}

Boolean Cel_Quiet(void)
{
    PrefsIn();
    return gPrefs.celQuiet != 0;
}

void Cel_SetQuiet(Boolean quiet)
{
    PrefsIn();
    gPrefs.celQuiet = quiet ? 1 : 0;
    gPrefsDirty = true;
    Cel_Flush();                         /* a setting: written now */
}

/* What a goal says: never the goal's number (it can be anything, and the
   picture has a fixed square), and not the same words each time. Each
   line 13 characters at most: they fit inside the ribbon banner. */
static void GoalWords(void)
{
    static const char *k[6][2] = {
        { "Goal met!",     "Well done."    },
        { "You did it!",   "Goal reached." },
        { "Well done!",    "Goal reached." },
        { "Bravo!",        "Goal met."     },
        { "Goal reached!", "Nicely done."  },
        { "Goal: done!",   "Nice work."    } };
    short i = (short)((unsigned short)Random() % 6);
    CStr(k[i][0], gLine1);
    CStr(k[i][1], gLine2);
}

void Cel_Goal(const unsigned char *detail)
{
    (void)detail;                        /* (the footer says the number) */
    if (Cel_Quiet() || gAnim >= 0) return;   /* one show at a time */
    GoalWords();
    Ding(false);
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
    Ding(false);
    Start(Deal(kMilestone));
}

void Cel_Play(short i)                   /* the Celebration Gallery */
{
    if (i == -3) {                       /* test: the Sound Driver, the way the */
        static ParamBlockRec pb;         /* Plus's own ROM plays sound: free-form, */
        static Ptr ff;                   /* asynchronous, no Sound Manager */
        if (gChan) { SndDisposeChannel(gChan, true); gChan = NULL; }
        if (pb.ioParam.ioResult > 0) return;          /* still ringing */
        if (!ff && gDing) {              /* mode, rate, then the samples */
            long n = 7718;               /* (snd 128: its sound header's length) */
            ff = NewPtr(6 + n);
            if (ff) {
                ((short *)ff)[0] = 0;                         /* ffMode */
                *(long *)(ff + 2) = 0x00008000L;              /* 11127 Hz: half of 22254 */
                BlockMove(*gDing + 36, ff + 6, n);            /* after the 36-byte headers */
            }
        }
        if (!ff) { gDingNote = 2; return; }
        pb.ioParam.ioCompletion = NULL;
        pb.ioParam.ioRefNum = -4;        /* the .Sound driver */
        pb.ioParam.ioBuffer = ff;
        pb.ioParam.ioReqCount = 6 + 7718;
        pb.ioParam.ioPosMode = 0;
        gDingErr = PBWriteAsync(&pb);
        gDingNote = gDingErr == noErr ? 1 : 4;
        return;
    }
    if (i == -2) {                       /* test: the plain way, as the Sound */
        if (gChan) { SndDisposeChannel(gChan, true); gChan = NULL; }   /* control */
        if (gDing) {                     /* panel plays (never two channels) */
            HLock(gDing);
            gDingErr = SndPlay(NULL, (void *)gDing, false);
            gDingNote = gDingErr == noErr ? 1 : 4;
        }
        return;
    }
    if (i < 0) { Ding(true); return; }       /* "Bell only": the sound on its own */
    GoalWords();
    Start(i);                            /* silent: picture and sound apart */
}
