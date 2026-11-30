#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "textbuf.h"
#include "markdown.h"
static void key(int c){EventRecord ev;memset(&ev,0,sizeof ev);ev.what=keyDown;ev.message=c;Ed_Key(&ev);}
static void show(const char*l){char b[200];short lv;long n=TB_Len();TB_Copy(0,n,b);b[n]=0;MD_SetCaret(Ed_Caret());MD_Invalidate();
 const unsigned char*s=MD_Parse(0,n,false,&lv);printf("%-8s [%s]%*s",l,b,(int)(16-n),"");for(long i=0;i<n;i++)putchar(s[i]&MD_HIDDEN?'h':s[i]&MD_STRIKE?'S':s[i]&MD_BOLD?'B':'.');putchar('\n');}
int main(void){ static GrafPort w; SetRect(&w.portRect,0,0,512,342); Ed_Init(&w);
  const char*seq[]={"~~ b ~~","** b **","~~b~~","**b**"};
  for(int k=0;k<4;k++){ Ed_SetText("",0); char l[4]={0}; for(const char*p=seq[k];*p;p++){ key(*p); l[0]=*p; show(l);} puts(""); }
  return 0;}
