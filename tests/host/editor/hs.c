#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "textbuf.h"
#include "markdown.h"
static void key(int c){EventRecord ev;memset(&ev,0,sizeof ev);ev.what=keyDown;ev.message=c;Ed_Key(&ev);}
static void typ(const char*p){for(;*p;p++)key(*p);}
static void show(const char*l){char b[200];short lv;long n=TB_Len();TB_Copy(0,n,b);b[n]=0;MD_SetCaret(-1);MD_Invalidate();
 const unsigned char*s=MD_Parse(0,n,false,&lv);printf("%-22s [%s] lv=%d ",l,b,lv);for(long i=0;i<n;i++)putchar(s[i]&MD_HIDDEN?'h':s[i]&MD_STRIKE?'S':'.');putchar('\n');}
int main(void){ static GrafPort w; SetRect(&w.portRect,0,0,512,342); Ed_Init(&w);
  Ed_SetText("",0); typ("~~## Title~~"); show("~~ first");
  Ed_SetText("",0); typ("~~Title~~"); key(0x01); typ("## "); show("~~ then Home ##");
  Ed_SetText("",0); typ("~~"); typ("##Title"); show("~~ then ##Title");
  Ed_SetText("",0); typ("## ~~Title~~"); show("## first");
  return 0;}
