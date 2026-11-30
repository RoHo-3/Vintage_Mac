#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "textbuf.h"
#include "markdown.h"
static void key(int c,int mods){EventRecord ev;memset(&ev,0,sizeof ev);ev.what=keyDown;ev.message=c;ev.modifiers=mods;Ed_Key(&ev);}
static void sty(const char*l){short lv;long n=TB_Len();const unsigned char*s=MD_Parse(MD_ParaStart(0),MD_ParaEnd(0),false,&lv);
 printf("%-22s ",l);for(long i=0;i<n;i++){char c=TB_Char(i);printf("%c",(s[i]&MD_HIDDEN)?'.':(s[i]&MD_BOLD)?(c>='a'&&c<='z'?c-32:c):c);}printf("\n");}
int main(void){
  static GrafPort win; SetRect(&win.portRect,0,0,512,342);
  Ed_Init(&win); Ed_SetText("",0);
  for(const char*p="ab **cd";*p;p++) key(*p,0); sty("open ** (CAPS=bold)");
  for(const char*p=" ef";*p;p++) key(*p,0); sty("still open");
  for(const char*p="** gh";*p;p++) key(*p,0); sty("closed");
  key(0x0D,0); for(const char*p="x **y";*p;p++) key(*p,0); key(0x1E,0); sty("caret left para 2");
  return 0;}
