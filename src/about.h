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
void    QR_Draw(short x, short y, short scale);   /* with its white border */
short   QR_Width(short scale);
Boolean Help_Build(Ptr *text, long *len);         /* Markdown; caller disposes */
short   About_Wrap(const char *t, short x, short y, short width, short lineH);   /* next baseline */

#endif
