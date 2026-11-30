#pragma once
#ifndef M_FILES
#define M_FILES
#include "Events.h"
typedef struct { OSType fdType, fdCreator; short fdFlags; Point fdLocation; short fdFldr; } FInfo;
OSErr FSOpen(ConstStringPtr,short,short*); OSErr FSRead(short,long*,void*); OSErr FSWrite(short,long*,const void*); OSErr FSClose(short); OSErr GetEOF(short,long*); OSErr SetEOF(short,long); OSErr SetFPos(short,short,long); OSErr Create(ConstStringPtr,short,OSType,OSType); OSErr FlushVol(void*,short); OSErr GetFInfo(ConstStringPtr,short,FInfo*); OSErr SetFInfo(ConstStringPtr,short,const FInfo*);
typedef unsigned char Str27[28]; typedef const unsigned char *ConstStr255Param; OSErr Rename(ConstStringPtr,short,ConstStringPtr); OSErr GetVol(unsigned char*,short*);
#endif
