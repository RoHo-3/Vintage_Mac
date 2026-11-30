#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "textbuf.h"
static void key(int c,int mods){EventRecord ev;memset(&ev,0,sizeof ev);ev.what=keyDown;ev.message=c;ev.modifiers=mods;Ed_Key(&ev);}
static void show(const char*l){static char b[200];long n=TB_Len();TB_Copy(0,n,b);b[n]=0;for(char*p=b;*p;p++)if(*p=='\r')*p='|';printf("%-28s [%s] caret=%ld\n",l,b,Ed_Caret());}
int main(void){
  static GrafPort win; SetRect(&win.portRect,0,0,512,342);
  Ed_Init(&win); Ed_SetText("line\r",5);
  key(0x1F,cmdKey); show("start");
  const char*t="### abc"; for(const char*p=t;*p;p++) key(*p,0); show("typed ### abc");
  for(int i=0;i<3;i++) key(0x08,0); show("3 backspaces");
  key(0x08,0); show("backspace (prefix)");
  key(0x08,0); show("backspace (join)");
  /* forward delete joining a heading */
  Ed_SetText("line\r## head",12); key(0x1E,cmdKey); key(0x1D,cmdKey); show("caret at end of line 1");
  key(0x7F,0); show("forward delete");
  return 0;}
