#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "textbuf.h"
#include "markdown.h"
static void keym(int c,int m){EventRecord ev;memset(&ev,0,sizeof ev);ev.what=keyDown;ev.message=c;ev.modifiers=m;Ed_Key(&ev);}
#define key(c) keym(c,0)
static void typ(const char*p){for(;*p;p++)key(*p);}
static void show(const char*l){char b[200];long n=TB_Len();TB_Copy(0,n,b);b[n]=0;for(char*p=b;*p;p++)if(*p=='\r')*p='|';printf("%-34s [%s] caret=%ld\n",l,b,Ed_Caret());}
int main(void){ static GrafPort w; SetRect(&w.portRect,0,0,512,342); Ed_Init(&w);
  Ed_SetText("",0); typ("> wise words\r\r"); show("typed > , Return x2");
  Ed_SetText("",0); typ(">wise words\r\r"); show("typed > no space, Return x2");
  Ed_SetText("",0); typ("wise words"); Ed_BlockFormat('q'); key(0x04); typ("\r\r"); show("Cmd-Shift-' then Return x2");
  Ed_SetText("",0); Ed_SetShowMarks(true); typ("> wise words\r\r"); show("markers shown, Return x2"); Ed_SetShowMarks(false);
  Ed_SetText("",0); typ("> wise words  \r\r"); show("trailing spaces, Return x2");
  Ed_SetText("intro\r",6); key(0x04); typ("> wise\r\r"); show("after a paragraph");
  return 0;}
