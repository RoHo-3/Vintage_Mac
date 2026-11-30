/*
 * QR codes made on the Mac: byte mode, level M, versions 1-10. See qr.c.
 */
#ifndef QR_H
#define QR_H
#ifndef QR_HOST_TEST
#include <Types.h>
#endif

short   QR_Make(const char *text);       /* modules a side (21-57), 0 if too long */
Boolean QR_Dark(short x, short y);       /* the last code made */

#endif
