#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "textbuf.h"
static void key(int c){EventRecord ev;memset(&ev,0,sizeof ev);ev.what=keyDown;ev.message=c;Ed_Key(&ev);}
static void show(const char*l){char b[100];long n=TB_Len();TB_Copy(0,n,b);b[n]=0;printf("%-14s [%s]\n",l,b);}
int main(void){ static GrafPort w; SetRect(&w.portRect,0,0,512,342); Ed_Init(&w);
  const char*t[]={"####text","#tag","## a","###### x","#######y",0};
  for(int i=0;t[i];i++){ Ed_SetText("",0); for(const char*p=t[i];*p;p++) key(*p); show(t[i]); }
  Ed_SetText("",0); for(const char*p="##ab";*p;p++) key(*p); Ed_Undo(); show("##ab, undo"); return 0; }
