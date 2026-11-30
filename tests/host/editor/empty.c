#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "textbuf.h"
#include "markdown.h"
static void key(int c,int mods){EventRecord ev;memset(&ev,0,sizeof ev);ev.what=keyDown;ev.message=c;ev.modifiers=mods;Ed_Key(&ev);}
static void para(const char*l){short lv;long b=MD_ParaEnd(0);const unsigned char*s=MD_Parse(0,b,false,&lv);
 printf("%-22s [",l);for(long i=0;i<b;i++){char c=TB_Char(i);int f=s[i];printf("%c",(f&MD_HIDDEN)?'.':(f&MD_BOLD)?(c>='a'&&c<='z'?c-32:c):c);}printf("] caret=%ld\n",Ed_Caret());}
int main(void){
  static GrafPort win; SetRect(&win.portRect,0,0,512,342);
  Ed_Init(&win); Ed_SetText("****",4); key(0x1D,0); para("click into ****");
  Ed_SetText("",0); for(const char*p="**ab**";*p;p++) key(*p,0); para("typed **ab**");
  for(int i=0;i<3;i++){key(0x08,0); para("backspace");}
  key(0x08,0); para("backspace");
  return 0;}
