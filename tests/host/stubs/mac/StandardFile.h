#pragma once
#include "Files.h"
typedef struct { Boolean good; Boolean copy; OSType fType; short vRefNum; short version; Str63 fName; } SFReply;
void SFGetFile(Point,ConstStringPtr,void*,short,void*,void*,SFReply*); void SFPutFile(Point,ConstStringPtr,ConstStringPtr,void*,SFReply*);
