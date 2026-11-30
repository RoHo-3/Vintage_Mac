#pragma once
#ifndef M_MEMORY
#define M_MEMORY
#define NULL ((void*)0)
typedef unsigned char Boolean; enum{false,true};
typedef char *Ptr; typedef Ptr *Handle; typedef long Size;
typedef const unsigned char *ConstStringPtr; typedef unsigned long ResType; typedef short OSErr; typedef unsigned char Str63[64]; typedef unsigned char Str31[32]; typedef unsigned long OSType; enum{noErr=0,dupFNErr=-48,eofErr=-39,fnfErr=-43,fsFromStart=1,fsFromLEOF=2};
Ptr NewPtr(Size); void DisposePtr(Ptr); void BlockMove(const void*,void*,Size);
Handle NewHandle(Size); void HLock(Handle); void HUnlock(Handle); void DisposeHandle(Handle);
#endif
