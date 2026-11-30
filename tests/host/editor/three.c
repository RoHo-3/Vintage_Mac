#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "textbuf.h"
#include "markdown.h"
static void key(int c){EventRecord ev;memset(&ev,0,sizeof ev);ev.what=keyDown;ev.message=c;Ed_Key(&ev);}
static void typ(const char*s){for(;*s;s++)key(*s);}
static void show(const char*l){short lv;long b=MD_ParaEnd(0);const unsigned char*st=MD_Parse(0,b,false,&lv);
 printf("%-34s [",l);for(long i=0;i<b;i++){char c=TB_Char(i);int f=st[i];printf("%c",(f&MD_HIDDEN)?'.':(f&MD_BOLD)?(c>='a'&&c<='z'?c-32:c):c);}printf("] caret=%ld\n",Ed_Caret());}
int main(void){ static GrafPort w; SetRect(&w.portRect,0,0,512,342); Ed_Init(&w);
  Ed_SetText("",0); typ("##Woke Up Laughing##"); show("1: heading (CAPS=bold, .=hidden)");
  Ed_SetText("",0); typ("**abc"); show("2: typed **abc"); key(8);key(8);key(8); show("2: 3 backspaces");
  Ed_SetText("",0); typ("**Woke Up Laughing** At"); show("3: typed");
  key(8);key(8);key(8); show("3: back over ' At'"); key(8); show("3: one more (reopen)"); typ(" more"); show("3: typed ' more' (bold?)");
  Ed_SetText("",0); typ("once more for the **people** in the back"); for(int i=0;i<12;i++) key(0x1C); for(int i=0;i<6;i++) key(8); show("people case (arrows)");
  return 0;}
