/*
 * The writing canvas: draws the text column, cursor and selection, and
 * handles typing, movement, mouse selection, undo and the clipboard.
 */
#ifndef EDITOR_H
#define EDITOR_H

#include <Quickdraw.h>
#include <Events.h>

Boolean Ed_Init(WindowPtr w);
void    Ed_DrawAll(void);
void    Ed_Idle(void);
void    Ed_Key(EventRecord *ev);           /* non-command keys and arrows */
void    Ed_Click(Point local, EventRecord *ev);
void    Ed_Activate(Boolean active);

void    Ed_Undo(void);
void    Ed_Redo(void);
void    Ed_Cut(void);
void    Ed_Copy(void);
void    Ed_Paste(void);
void    Ed_SelectAll(void);

/* True if MDW Mono didn't load and Monaco is being used instead. */
Boolean Ed_UsingFallbackFont(void);

/* Change tracking for autosave: weighted characters changed since the
   last Ed_ClearChanges (paste, cut, undo count at least 50). */
long          Ed_ChangeWeight(void);
unsigned long Ed_FirstChangeTick(void);
unsigned long Ed_LastEditTick(void);
void          Ed_ClearChanges(void);
long          Ed_Caret(void);

/* Replace the whole document (no undo). */
Boolean Ed_SetText(const char *text, long len);
void    Ed_AdoptText(void);         /* the buffer was filled directly */

/* Markdown markers shown or hidden (a per-document setting). */
void    Ed_SetShowMarks(Boolean on);
Boolean Ed_ShowMarks(void);
void    Ed_Hold(Boolean hold);
Boolean Ed_IsHeld(void);
/* Paragraph formats for the paragraphs the selection touches: 0 normal,
   1-6 heading, 'b' bulleted / 'n' numbered / 't' task list, 'q' quote.
   One that all of them already have is taken off. */
void    Ed_BlockFormat(short what);
void    Ed_Format(char marker, short count);   /* Cmd-B ('*',2), Cmd-I ('*',1), Cmd-E ('`',1) */

/* Fonts: 0 = MDW Mono, else a system font ID (Monaco 4, Courier 22, New
   York 2, Geneva 3, Times 20, Helvetica 21, Palatino 16), fixed-width or
   proportional: lines are measured per character. One
   choice for the whole app; headings scale from the body size. */
void    Ed_SetFontChoice(short fontID, short bodySize);
Boolean Ed_FontAvailable(short fontID);
short   Ed_FontID(void);
short   Ed_BodySize(void);
short   Ed_StepBodySize(short dir); /* next real body size up/down (wraps) */      /* true while the Library covers the text */

void    Ed_SetCaret(long pos);      /* places the cursor and scrolls to it */
Boolean Ed_HasSelection(void);
void    Ed_HideCaret(void);         /* before something covers the page */
Boolean Ed_ClickWasHold(void);      /* the last click was a press and hold */
void    Ed_SelectionBounds(Rect *firstLine, Rect *lastLine);   /* on screen */
Boolean Ed_HasHeadings(void);
void    Ed_JumpSection(short dir);   /* next (1) / previous (-1) heading */

short   Ed_NextTK(short *which);     /* select the next TK; how many there are */
void    Ed_InsertTK(void);

void Ed_InsertTable(void);
void Ed_ShiftFrame(short px);       /* the framed page's top moves: slide it */
void Ed_InsertOwnLines(const char *t, short n, short selA, short selB);
void Ed_ReplaceRange(long a, long b, const char *s, long n);   /* one Undo */          /* a 2-column table at the cursor */
Boolean Ed_InsertFootnote(void);    /* false inside a note */
Boolean Ed_JumpFootnote(void);      /* mark <-> note; false if on neither */

void    Ed_SelRange(long *start, long *end);
long    Ed_PosAt(Point pt);            /* the text position under a point */
Boolean Ed_HasTK(void);               /* the text holds a TK placeholder */
/* Find (findbar.c): the page lower by px; matches of pat boxed (empty:
   none); search, count, replace; Replace All as one edit (-1: no memory). */
void    Ed_SetTopInset(short px);
void    Ed_SetFrame(Boolean on, short px);   /* the find bar: a window */
void    Ed_SetSmart(Boolean on);       /* smart quotes and dashes */
Boolean Ed_Smart(void);
void    Ed_SetHighlight(const unsigned char *pat);
void    Ed_SetMatchTK(Boolean on);     /* matches follow the TK rule (pat "TK") */
long    Ed_FindFrom(const unsigned char *pat, long from, short dir);
long    Ed_CountMatches(const unsigned char *pat, long at, long *before);
void    Ed_ReplaceSelection(const unsigned char *s);
long    Ed_ReplaceAll(const unsigned char *pat, const unsigned char *rep);
/* A past version shown in place, read only: the live text, cursor,
   scroll and Undo are kept aside and come back with Ed_ViewEnd. */
Boolean Ed_ViewText(const char *t, long n, Boolean diffs);   /* diffs: mark changed paragraphs */
void    Ed_ViewEnd(void);
Boolean Ed_Viewing(void);
long    Ed_ViewDiffs(void);            /* paragraphs that differ from now */
void    Ed_DeleteSelection(void);

void    Ed_Select(long a, long b);

#endif
