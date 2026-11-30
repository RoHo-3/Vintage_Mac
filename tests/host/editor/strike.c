#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "textbuf.h"
#include "markdown.h"
static void keym(int c,int m){EventRecord ev;memset(&ev,0,sizeof ev);ev.what=keyDown;ev.message=c;ev.modifiers=m;Ed_Key(&ev);}
#define key(c) keym(c,0)
static void st(const char*t){ short lv; long n=strlen(t); Ed_SetText(t,n); MD_SetCaret(-1); MD_Invalidate();
  const unsigned char*s=MD_Parse(0,n,false,&lv); printf("%-16s ",t); for(long i=0;i<n;i++) putchar(s[i]&MD_HIDDEN?'h':s[i]&MD_STRIKE?'S':'.'); putchar('\n');}
static void show(const char*l){char b[200];long n=TB_Len();TB_Copy(0,n,b);b[n]=0;printf("%-26s [%s] caret=%ld\n",l,b,Ed_Caret());}
int main(void){ static GrafPort w; SetRect(&w.portRect,0,0,512,342); Ed_Init(&w);
  st("a ~~gone~~ b"); st("~~x~~"); st("~one~ two"); st("~~open"); st("a ~~ b ~~ c"); st("**~~both~~**"); st("a ** b ** c"); st("x~~y~~z");
  Ed_SetText("",0); for(const char*p="a ~~";*p;p++) key(*p); show("typed ~~"); key(0x08); show("bs"); key(0x08); show("bs");
  Ed_SetText("cut this",8); Ed_SetCaret(4); for(int i=0;i<4;i++) keym(0x1D,shiftKey); Ed_Format('~',2); show("format strike"); Ed_Format('~',2); show("unformat");
  return 0;}
