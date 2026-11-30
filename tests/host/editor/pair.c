#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "textbuf.h"
static void key(int c){EventRecord ev;memset(&ev,0,sizeof ev);ev.what=keyDown;ev.message=c;Ed_Key(&ev);}
static void show(const char*l){char b[200];long n=TB_Len();TB_Copy(0,n,b);b[n]=0;printf("%-30s [%s] caret=%ld\n",l,b,Ed_Caret());}
int main(void){ static GrafPort w; SetRect(&w.portRect,0,0,512,342); Ed_Init(&w);
  Ed_SetText("",0); for(const char*p="once more for the **people** in the back";*p;p++) key(*p); show("typed");
  for(int i=0;i<12;i++) key(0x1C); show("caret after people");
  /* caret: arrows step over hidden; now delete people */
  for(int i=0;i<6;i++) key(0x08); show("deleted people");
  key('x'); show("typed x (plain?)");
  Ed_SetText("",0); for(const char*p="an *idea* here";*p;p++) key(*p); for(int i=0;i<5;i++) key(0x1C); for(int i=0;i<4;i++) key(0x08); show("italic emptied");
  Ed_SetText("",0); for(const char*p="a **bold**";*p;p++) key(*p); key(0x08); show("typed close, backspace");
  Ed_SetText("",0); for(const char*p="x **y";*p;p++) key(*p); key(0x08); key(0x08); show("typed open+y, bs x2");
  Ed_SetText("go **far** now",14); key(0x01); for(int i=0;i<3;i++) key(0x1D); show("caret before **far"); key(0x7F); key(0x7F); key(0x7F); show("fwd-delete through far");
  return 0;}
