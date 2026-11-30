#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "textbuf.h"
#include "markdown.h"
static void key(int c){EventRecord ev;memset(&ev,0,sizeof ev);ev.what=keyDown;ev.message=c;Ed_Key(&ev);}
static void typ(const char*p){for(;*p;p++)key(*p);}
static void show(const char*l){char b[200];short lv;long n=TB_Len();TB_Copy(0,n,b);b[n]=0;MD_SetCaret(Ed_Caret());MD_Invalidate();
 const unsigned char*s=MD_Parse(0,n,false,&lv);printf("%-30s [%s] caret=%ld ",l,b,Ed_Caret());for(long i=0;i<n;i++)putchar(s[i]&MD_HIDDEN?'h':s[i]&MD_BOLD?'B':'.');putchar('\n');}
int main(void){ static GrafPort w; SetRect(&w.portRect,0,0,512,342); Ed_Init(&w);
  const char *starts[]={"**love**","**love** "};
  for(int k=0;k<2;k++) for(int del=1; del<=6; del++){ Ed_SetText("",0); typ(starts[k]); key(0x1C); key(0x1D);  /* cursor moved: not just-typed */
    for(int i=0;i<del;i++) key(0x08); char l[60]; sprintf(l,"'%s' arrows, %d bs",starts[k],del); show(l); typ("- item"); show("   then '- item'"); }
  return 0;}
