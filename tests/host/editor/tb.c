#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "textbuf.h"
#include "layout.h"
static void key(int c){EventRecord ev;memset(&ev,0,sizeof ev);ev.what=keyDown;ev.message=c;Ed_Key(&ev);}
static void show(const char*l){char b[200];long n=TB_Len();TB_Copy(0,n,b);b[n]=0;for(char*p=b;*p;p++)if(*p=='\r')*p='|';printf("%-22s [%s] line0 H%d\n",l,b,LY_Level(0));}
int main(void){ static GrafPort w; SetRect(&w.portRect,0,0,512,342); Ed_Init(&w);
  Ed_SetText("",0); const char*t="Task Boxes\r- [ ] one"; char l[4]={0};
  for(const char*p=t;*p;p++){ key(*p); l[0]=*p=='\r'?'R':*p; show(l);}
  Ed_SetText("",0); const char*u="Title\r---"; for(const char*p=u;*p;p++){ key(*p); l[0]=*p=='\r'?'R':*p; show(l);}
  key(0x1E); show("cursor up off ---");
  return 0;}
