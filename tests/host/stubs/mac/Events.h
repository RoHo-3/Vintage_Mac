#pragma once
#ifndef M_EV
#define M_EV
#include "Quickdraw.h"
typedef struct { short what; long message; unsigned long when; Point where; short modifiers; } EventRecord;
enum { everyEvent=-1, mouseDown=1, keyDown=3, autoKey=5, updateEvt=6, activateEvt=8, osEvt=15,
 charCodeMask=0xFF, cmdKey=0x100, shiftKey=0x200, optionKey=0x800, activeFlag=1 };
unsigned long TickCount(void); Boolean StillDown(void); void GetMouse(Point*);
Boolean WaitNextEvent(short,EventRecord*,unsigned long,void*); Boolean GetNextEvent(short,EventRecord*);
void FlushEvents(short,short); void SystemTask(void);
long ZeroScrap(void); long PutScrap(long,ResType,const void*); long GetScrap(Handle,ResType,long*);
#endif
