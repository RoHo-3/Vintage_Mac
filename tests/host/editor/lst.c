#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "textbuf.h"
#include "layout.h"
#include "markdown.h"
static void keym(int c,int m){EventRecord ev;memset(&ev,0,sizeof ev);ev.what=keyDown;ev.message=c;ev.modifiers=m;Ed_Key(&ev);}
#define key(c) keym(c,0)
static void typ(const char*p){for(;*p;p++)key(*p);}
static void show(const char*l){char b[400];long n=TB_Len();TB_Copy(0,n,b);b[n]=0;for(char*p=b;*p;p++)if(*p=='\r')*p='|';printf("%-30s [%s] caret=%ld\n",l,b,Ed_Caret());}
int main(void){ static GrafPort w; SetRect(&w.portRect,0,0,512,342); Ed_Init(&w);
  Ed_SetText("",0); typ("- one\rtwo"); show("bullet + Return");
  key('\r'); key('\r'); show("Return on empty item ends");
  Ed_SetText("",0); typ("1. a\rb\rc"); show("numbered continues");
  Ed_SetText("",0); typ("- [x] done\rnext"); show("task continues unchecked");
  Ed_SetText("",0); typ("> quoted\rmore\r\r"); show("quote continues, empty ends");
  Ed_SetText("",0); typ("> > deep\r\r"); show("nested quote: drop one level");
  Ed_SetText("",0); typ("- a\rb"); key(0x09); show("Tab nests under a");
  typ("\rc"); show("nested continues");
  key(0x09); show("Tab again: deeper");
  keym(0x09,shiftKey); show("Shift-Tab back to b level");
  key('\r'); key('\r'); show("empty nested: out a level");
  key('\r'); show("empty top-level: ends");
  Ed_SetText("",0); typ("1. a\rb"); key(0x09); show("Tab under 1. = 3 spaces");
  Ed_SetText("first",5); key(0x09); show("Tab, first item: no nest (plain tab)");
  Ed_SetText("x\ry\rz",5); Ed_SelectAll(); Ed_BlockFormat('n'); show("number 3 lines");
  Ed_BlockFormat('n'); show("toggle off");
  Ed_BlockFormat('b'); show("bullets");
  Ed_BlockFormat('t'); show("bullets -> tasks");
  Ed_BlockFormat('q'); show("quote all");
  Ed_BlockFormat('q'); show("unquote");
  Ed_SetText("Title here",10); Ed_BlockFormat(2); show("H2");
  Ed_BlockFormat(3); show("H3");
  Ed_BlockFormat(3); show("H3 again: off");
  Ed_SetText("- item",6); Ed_BlockFormat(1); show("H1 inside list item");
  Ed_Undo(); show("undo");
  Ed_SetText("- a",3); Ed_SetCaret(3); key(0x08); show("bs at item start? (caret 3)");
  Ed_SetText("- abc",5); Ed_SetCaret(2); key(0x08); show("bs at text start: plain para");
  Ed_SetText("> - abc",7); Ed_SetCaret(4); key(0x08); show("bs in quoted item");
  Ed_SetText("- [ ] buy",9); { Point p; p.h=46+18-8; p.v=24+5; EventRecord ev; memset(&ev,0,sizeof ev); ev.when=1000; Ed_Click(p,&ev);} show("click box");
  { Point p; p.h=46+18-8; p.v=24+5; EventRecord ev; memset(&ev,0,sizeof ev); ev.when=5000; Ed_Click(p,&ev);} show("click box again");
  return 0;}
