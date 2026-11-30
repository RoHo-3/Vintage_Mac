#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "textbuf.h"
static void key(int c,int mods){EventRecord ev;memset(&ev,0,sizeof ev);ev.what=keyDown;ev.message=c;ev.modifiers=mods;Ed_Key(&ev);}
int main(void){
  static GrafPort win; SetRect(&win.portRect,0,0,512,342);
  Ed_Init(&win);
  Ed_SetText("# Mac MD Write\rbody",19); printf("open: caret=%ld (want 2)\n",Ed_Caret());
  key(0x1F,cmdKey); key(0x01,0); printf("home: caret=%ld (want 2)\n",Ed_Caret());
  key(0x1F,0); key(0x1C,cmdKey); printf("line start of body: caret=%ld (want 15)\n",Ed_Caret());
  key(0x1E,0); key(0x1C,cmdKey); printf("up + line start: caret=%ld (want 2)\n",Ed_Caret());
  Ed_SetText("plain",5); printf("plain: caret=%ld (want 0)\n",Ed_Caret());
  Ed_SetShowMarks(true); Ed_SetText("## Head",7); printf("marks shown: caret=%ld (want 0)\n",Ed_Caret());
  return 0;}
