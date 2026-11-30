#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "textbuf.h"
#include "markdown.h"
static void key(int c,int mods){EventRecord ev;memset(&ev,0,sizeof ev);ev.what=keyDown;ev.message=c;ev.modifiers=mods;Ed_Key(&ev);}
static void para(const char*l,long at){short lv;long a=MD_ParaStart(at),b=MD_ParaEnd(at);const unsigned char*s=MD_Parse(a,b,false,&lv);
 printf("%-26s ",l);for(long i=a;i<b;i++){char c=TB_Char(i);int f=s[i-a];printf("%c",(f&MD_HIDDEN)?'.':(f&MD_BOLD)?(c>='a'&&c<='z'?c-32:c):(f&MD_ITALIC)?'/':c);}printf("\n");}
int main(void){
  static GrafPort win; SetRect(&win.portRect,0,0,512,342);
  Ed_Init(&win); Ed_SetText("first\r",6); key(0x1F,cmdKey);
  for(const char*p="x **yz";*p;p++) key(*p,0); para("typing in para 2",6);
  key(0x1E,0); para("cursor up: para 2",6); para("para 1",0);
  key(0x1F,0); key(0x1D,cmdKey); para("back in para 2",6);
  Ed_SetText("",0); for(const char*p="a *b";*p;p++) key(*p,0); para("open * (/=italic)",0);
  Ed_SetText("",0); for(const char*p="* item";*p;p++) key(*p,0); para("bullet stays visible",0);
  return 0;}
