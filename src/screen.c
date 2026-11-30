/* Whole-window composition off screen (see screen.h).
   The window's port is pointed at an off-screen bitmap with SetPortBits,
   so every routine that draws in the window, including the editor's own
   line-at-a-time CopyBits, draws there unchanged. The window's coordinates
   map one to one: the bitmap's bounds are the window's portRect. */
#include <Quickdraw.h>
#include <Windows.h>
#include <Memory.h>
#include "screen.h"

static BitMap    gOff, gSaved;
static Ptr       gBits;
static short     gDepth;
static Boolean   gOn;                      /* the outermost Begin redirected */
static WindowPtr gW;

Boolean Scr_Active(void) { return gOn; }

void Scr_Begin(WindowPtr w)
{
    GrafPtr old;
    if (gDepth++ > 0 || !w) return;
    if (!gBits) {
        Rect r = w->portRect;
        short rb = (short)(((r.right - r.left + 15) / 16) * 2);
        gBits = NewPtr((long)rb * (r.bottom - r.top));
        if (!gBits) return;              /* no memory: straight to the screen */
        gOff.baseAddr = gBits;
        gOff.rowBytes = rb;
        gOff.bounds = r;
    }
    gW = w;
    GetPort(&old);
    SetPort(w);
    gSaved = w->portBits;
    CopyBits(&gSaved, &gOff, &w->portRect, &w->portRect, srcCopy, NULL);
    SetPortBits(&gOff);
    gOn = true;
    SetPort(old);
}

void Scr_End(void)
{
    GrafPtr old;
    RgnHandle clip;
    if (gDepth == 0 || --gDepth > 0 || !gOn) return;
    gOn = false;
    GetPort(&old);
    SetPort(gW);
    SetPortBits(&gSaved);
    clip = NewRgn();
    if (clip) { GetClip(clip); ClipRect(&gW->portRect); }
    CopyBits(&gOff, &gSaved, &gW->portRect, &gW->portRect, srcCopy, NULL);
    if (clip) { SetClip(clip); DisposeRgn(clip); }
    SetPort(old);
}
