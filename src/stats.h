/*
 * Stats for Writers: totals that only grow, and milestones. See stats.c
 * (how to add a milestone is at the top).
 */
#ifndef STATS_H
#define STATS_H
#include "files.h"

void    Stats_NoteWords(long added);       /* new words since the last count */
void    Stats_Tick(unsigned long lastKey); /* every idle: time while writing */
void    Stats_DocMade(void);
void    Stats_Hold(Boolean held);         /* the app's own documents don't count */
void    Stats_GoalMet(void);
void    Stats_CutKept(void);
void    Stats_FootnoteAdded(void);
void    Stats_Pause(void);                 /* the writer paused: celebrate, save */
void    Stats_DocumentChanging(void);      /* before another document opens */
void    Stats_Flush(Boolean force);        /* write what's pending (quit: force) */

const Prefs *Stats_Totals(void);
Boolean Stats_HasUnseen(void);             /* the drawer row's dot */
short   Stats_MilestoneCount(void);
Boolean Stats_Milestone(short i, const char **title, const char **note,
                        unsigned long *when, Boolean *unseen);   /* false: not reached */
void    Stats_MarkSeen(void);              /* the blade was opened */
Boolean Stats_ForWriting(short vol, long dir, long *words, long *secs, long *days);
#endif
