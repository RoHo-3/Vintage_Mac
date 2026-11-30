#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "textbuf.h"
#include "markdown.h"
static void st(const char*t){ short lv; long n=strlen(t); Ed_SetText(t,n); MD_SetCaret(-1); MD_Invalidate();
  const unsigned char*s=MD_Parse(0,n,false,&lv); printf("%-20s ",t); for(long i=0;i<n;i++) putchar(s[i]&MD_HIDDEN?'h':s[i]&MD_STRIKE?'S':s[i]&MD_BOLD?'B':s[i]&MD_ITALIC?'I':'.'); putchar('\n');}
int main(void){ static GrafPort w; SetRect(&w.portRect,0,0,512,342); Ed_Init(&w);
  const char*t[]={"a ~~ b ~~ c","a ** b ** c","a * b * c","a _ b _ c","~~ok~~ x","**ok** x","*ok* x","**a **b**","*a *b*","a **b** c **d**","x ~~a ~~b~~"};
  for(int k=0;k<11;k++) st(t[k]); return 0;}
