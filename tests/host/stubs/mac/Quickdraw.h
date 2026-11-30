#pragma once
#ifndef M_QD
#define M_QD
#include "Memory.h"
typedef struct { short top,left,bottom,right; } Rect;
typedef struct { short v,h; } Point;
typedef struct { short ascent,descent,widMax,leading; } FontInfo;
typedef struct { Ptr baseAddr; short rowBytes; Rect bounds; } BitMap;
typedef struct Region **RgnHandle;
typedef unsigned char Style; enum { bold=1, italic=2, underline=4, condense=32, srcCopy=0, patCopy=8, patOr=9, patXor=10, patBic=11 };
typedef struct GrafPort { BitMap portBits; Rect portRect; RgnHandle visRgn; } GrafPort, *GrafPtr;
typedef GrafPtr WindowPtr;
typedef struct { short data[16]; } Cursor; typedef Cursor *CursPtr, **CursHandle;
typedef struct { unsigned char pat[8]; } Pattern;
struct QDGlobals { GrafPtr thePort; BitMap screenBits; Pattern gray; }; extern struct QDGlobals qd;
void InitGraf(void*); void SetPort(GrafPtr); void GetPort(GrafPtr*); void SetRect(Rect*,short,short,short,short);
void EraseRect(const Rect*); void PenPat(const Pattern*); void PenNormal(void); void PenMode(short); Boolean EqualRect(const Rect*,const Rect*); Boolean EmptyRect(const Rect*); void InvertRect(const Rect*); void MoveTo(short,short);
void DrawText(const void*,short,short); void TextFont(short); void TextSize(short);
void GetFontInfo(FontInfo*); short CharWidth(short); void GlobalToLocal(Point*);
void SetCursor(const Cursor*); void TextFace(short); RgnHandle NewRgn(void); void UnionRgn(RgnHandle,RgnHandle,RgnHandle); void DiffRgn(RgnHandle,RgnHandle,RgnHandle); void LineTo(short,short); void GetPen(Point*); void FrameRect(const Rect*); void PaintRect(const Rect*); void PaintOval(const Rect*); void FrameOval(const Rect*); void FillOval(const Rect*,const Pattern*); short StringWidth(ConstStringPtr); void DrawString(ConstStringPtr); void InvalRect(const Rect*); enum{systemFont=0}; void OpenPort(GrafPtr); void SetPortBits(const BitMap*); void PortSize(short,short); void RectRgn(RgnHandle,const Rect*); void ClipRect(const Rect*); void CopyBits(const BitMap*,const BitMap*,const Rect*,const Rect*,short,RgnHandle); void InitCursor(void); void ObscureCursor(void);
#endif
/* regions, for the editor's clipped drawing (stubs: nothing is drawn) */
void GetClip(RgnHandle r);
void SetClip(RgnHandle r);
void SectRgn(RgnHandle a, RgnHandle b, RgnHandle dst);
short TextWidth(const void*,short,short); void InsetRect(Rect*,short,short);
void ScrollRect(const Rect*,short,short,RgnHandle);
