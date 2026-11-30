#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "textbuf.h"
static char scrap[400]; static long scrapN;
static void key(int c,int m){EventRecord ev;memset(&ev,0,sizeof ev);ev.what=keyDown;ev.message=c;ev.modifiers=m;Ed_Key(&ev);}
static void show(const char*l){char b[200];long n=TB_Len();TB_Copy(0,n,b);b[n]=0;printf("%-30s [%s]\n",l,b);}
int main(void){ static GrafPort w; SetRect(&w.portRect,0,0,512,342); Ed_Init(&w);
  Ed_SetText("say hello world now",19); Ed_SetCaret(4); for(int i=0;i<11;i++) key(0x1D,shiftKey); Ed_Format('*',2); show("Cmd-B on 'hello world'");
  Ed_Format('*',2); show("Cmd-B again (unwrap)");
  Ed_Format('*',1); show("Cmd-I"); Ed_Format('`',1); show("Cmd-E on top");
  Ed_Undo(); show("undo (one step)");
  Ed_SetText("x",1); key(0x1F,0); Ed_Format('*',2); key('b',0); key('o',0); show("empty sel: Cmd-B, type 'bo'");
  return 0;}
