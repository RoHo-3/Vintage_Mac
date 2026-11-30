#pragma once
#include "Events.h"
enum{inMenuBar=1,inSysWindow=2,inContent=3,plainDBox=2};
void InitWindows(void); WindowPtr NewWindow(void*,const Rect*,ConstStringPtr,Boolean,short,WindowPtr,Boolean,long);
short FindWindow(Point,WindowPtr*); void SystemClick(const EventRecord*,WindowPtr); void BeginUpdate(WindowPtr); void EndUpdate(WindowPtr);
