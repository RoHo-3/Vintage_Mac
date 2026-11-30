#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "textbuf.h"
extern char scrap[]; extern long scrapLen;
static void sel(long a,long b){ Ed_SetCaret(a); }
static void key(int c,int m){EventRecord ev;memset(&ev,0,sizeof ev);ev.what=keyDown;ev.message=c;ev.modifiers=m;Ed_Key(&ev);}
static void copy(const char*t,long a,long n,const char*l){ Ed_SetText(t,strlen(t)); Ed_SetCaret(a); for(long i=0;i<n;i++) key(0x1D,shiftKey); Ed_Copy(); printf("%-34s -> [%.*s]\n",l,(int)scrapLen,scrap); }
int main(void){ static GrafPort w; SetRect(&w.portRect,0,0,512,342); Ed_Init(&w);
  copy("a **bold phrase** z",9,6,"inside bold: 'phrase'");
  copy("a **bold phrase** z",0,6,"from 'a ' into bold");
  copy("an *idea* here",5,7,"from italic out: 'dea here'");
  copy("plain words",0,5,"plain");
  return 0;}
