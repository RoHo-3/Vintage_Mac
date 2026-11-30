#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "textbuf.h"
#include "markdown.h"
static void key(int c){EventRecord ev;memset(&ev,0,sizeof ev);ev.what=keyDown;ev.message=c;Ed_Key(&ev);}
static void typ(const char*p){for(;*p;p++)key(*p);}
static void show(const char*l){char b[200];long n=TB_Len();TB_Copy(0,n,b);b[n]=0;for(char*p=b;*p;p++)if(*p=='\r')*p='|';printf("%-34s [%s]\n",l,b);}
int main(void){ static GrafPort w; SetRect(&w.portRect,0,0,512,342); Ed_Init(&w);
  int seq[]={0x1d,0x08,0x1c,0x08,0x08,0x1c,0x0d,0x1c}; Ed_SetText("",0); typ("**love**"); for(int i=0;i<8;i++) key(seq[i]); show("found state"); typ("- item"); show("  then '- item'");
  Ed_SetText("",0); typ("**love**"); typ("\r**"); show("typed ** on new line"); typ("bold"); show("  then 'bold' (stays bold)");
  Ed_SetText("",0); typ("say **"); typ("hi**"); show("say **hi** typed");
  return 0;}
