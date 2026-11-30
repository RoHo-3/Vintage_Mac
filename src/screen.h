/* Whole-window drawing off screen, shown in one CopyBits (screen.c). */
#ifndef SCREEN_H
#define SCREEN_H
#include <Quickdraw.h>
#include <Windows.h>

/* From Scr_Begin to Scr_End, everything drawn in the window goes to a
   window-sized bitmap kept off screen, which starts as a copy of the
   screen; Scr_End shows it all at once. Pairs nest; only the outermost
   pair copies. Without the memory (22K), drawing just goes to the screen. */
void Scr_Begin(WindowPtr w);
void Scr_End(void);
Boolean Scr_Active(void);

#endif
