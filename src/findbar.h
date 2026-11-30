/*
 * The find bar (Find, Find Again, Replace) and viewing a past version in
 * place: one two-row bar across the top of the page. See findbar.c.
 */
#ifndef FINDBAR_H
#define FINDBAR_H
#include <Quickdraw.h>
#include <Events.h>
#include <Windows.h>

void    Bar_Init(WindowPtr w);
Boolean Bar_IsOpen(void);
Boolean Bar_IsViewing(void);           /* a past version is shown */
Boolean Bar_IsHelp(void);              /* Help is shown */
short   Bar_Height(void);
void    Bar_OpenFind(void);            /* Cmd-F */
void    Bar_SetOrigin(const Rect *r);  /* the drawer row it opened from */
void    Bar_NextTK(void);              /* the bar in TK mode, next TK */
void    Bar_Next(short dir);           /* Cmd-G (1), Cmd-Shift-G (-1) */
void    Bar_Replace(Boolean all);
void    Bar_Close(void);               /* Esc; a version: back to now */
Boolean Bar_View(short version);       /* History: view in place (-1 latest) */
void    Bar_Step(short dir);           /* Cmd-< older (-1), Cmd-> newer (1) */
void    Bar_OpenCopy(void);            /* the viewed version, as a copy */
Boolean Bar_Help(void);                /* Help, read only, searchable (Cmd-?) */
Boolean Bar_Key(EventRecord *ev);      /* true: the bar took it */
Boolean Bar_Click(Point pt, Boolean shift);   /* true: it was in the bar */
Boolean Bar_Paste(void);               /* Cmd-V into a field */
Boolean Bar_FieldCommand(char c);      /* Cmd-C, X, A in a field */
void    Bar_Draw(void);
void    Bar_ShowTiming(void);          /* Cmd-K Window Timing (test builds) */
void    Bar_Idle(void);
#endif
