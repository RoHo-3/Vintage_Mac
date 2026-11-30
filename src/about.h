/*
 * About (a card with the app's purpose and a QR code to the Issues page)
 * and Help (a read-only page made from the command table). See about.c.
 */
#ifndef ABOUT_H
#define ABOUT_H
#include <Windows.h>

void    About_Init(WindowPtr w);
void    About_Open(void);
void    About_Close(void);
Boolean About_IsOpen(void);
void    About_Draw(void);
void    About_OpenLink(const char *url);       /* a web link: address and QR code */
void    QR_Draw(const char *text, short x, short y, short scale);   /* with its border */
short   QR_Width(const char *text, short scale);
extern const char kIssuesURL[];                /* the project's Issues page */
Boolean Help_Build(Ptr *text, long *len);
short   Help_Answer(const unsigned char *q, long *starts, long *ends, short max);   /* "How do I…" */         /* Markdown; caller disposes */
short   About_Wrap(const char *t, short x, short y, short width, short lineH);   /* next baseline */

#endif
