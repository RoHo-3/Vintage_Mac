/*
 * Celebrations: a bell and a short animation in a small square when a
 * Focus goal is met or a Stats milestone reached. See celebrate.c (how to
 * add an animation is at the top).
 */
#ifndef CELEBRATE_H
#define CELEBRATE_H
#include <Windows.h>

/* The Celebration Gallery (Cmd-K) plays every animation on demand, for
   judging them in the emulator. Test builds only: set to 0 in the
   release readiness pass (ROADMAP.md). */
#define kCelebrationGallery 1

void        Cel_Init(WindowPtr w);
void        Cel_Goal(const unsigned char *detail);     /* "500 new words" */
void        Cel_Milestone(const unsigned char *title); /* "1,000 words" */
void        Cel_Play(short i);                         /* the gallery */
short       Cel_Count(void);
const char *Cel_Name(short i);
Boolean     Cel_Active(void);
Boolean     Cel_JustPlayed(void);                      /* one played moments ago */
void        Cel_Idle(void);                            /* steps the frames */
void        Cel_BellNote(unsigned char *out);          /* the gallery: what the bell did */
void        Cel_Redraw(void);                          /* after an update */
void        Cel_Stop(void);
Boolean     Cel_Quiet(void);                           /* Settings: Quiet */
void        Cel_SetQuiet(Boolean quiet);
void        Cel_Quit(void);                            /* stop the bell (quitting) */
void        Cel_Flush(void);                           /* at a pause, at quit */
#endif
