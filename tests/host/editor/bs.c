#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "textbuf.h"
#include "markdown.h"
static void key(int c,int mods){EventRecord ev;memset(&ev,0,sizeof ev);ev.what=keyDown;ev.message=c;ev.modifiers=mods;Ed_Key(&ev);}
static void para(const char*l){short lv;long a=0,b=MD_ParaEnd(0);const unsigned char*s=MD_Parse(a,b,false,&lv);
 printf("%-24s ",l);for(long i=a;i<b;i++){char c=TB_Char(i);int f=s[i-a];printf("%c",(f&MD_HIDDEN)?'.':(f&MD_BOLD)?(c>='a'&&c<='z'?c-32:c):c);}printf("   caret=%ld\n",Ed_Caret());}
int main(void){
  static GrafPort win; SetRect(&win.portRect,0,0,512,342);
  Ed_Init(&win); Ed_SetText("",0);
  for(const char*p="a **bold**";*p;p++) key(*p,0); para("closed");
  key(0x08,0); para("backspace: close gone");
  for(const char*p=" too**";*p;p++) key(*p,0); para("re-closed later");
  key(0x08,0); key(0x08,0); para("bs x2");
  key(0x01,0); key(0x1D,0); key(0x1D,0); key(0x7F,0); para("fwd-del at opener");
  return 0;}
