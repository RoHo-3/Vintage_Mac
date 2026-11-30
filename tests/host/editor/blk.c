#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "textbuf.h"
#include "layout.h"
#include "markdown.h"
int main(void){ static GrafPort w; SetRect(&w.portRect,0,0,512,342); Ed_Init(&w);
  const char *t="> quote\r> > deep\r- one\r  - two\r* star\r+ plus\r1. first\r12) twelve\r- [ ] task\r- [x] done\r-no\r1.no\r---\r* * *\rTitle\r===\rSub\r---\r```c\rcode *x* # y\r```\rafter\rline\\\rnext \\*lit\\*\r> - [ ] quoted task\r> ## qh\r#5 tag\r- # h in list";
  Ed_SetText(t,strlen(t)); Ed_SetCaret(TB_Len()); Ed_SetCaret(0);
  static const char *K[]={"plain","bullet","ordered","task","done","rule","syntax","code"};
  for(long i=0;i<LY_Count();i++){ char b[80]; long s=LY_Start(i),e=LY_End(i); TB_Copy(s,e-s,b); b[e-s]=0;
    unsigned char k=LY_Block(i); short lv; const unsigned char*st=MD_Parse(s,MD_ParaEnd(s),false,&lv);
    char m[80]; for(long j=0;j<e-s;j++) m[j]=st[j]&MD_HIDDEN?'h':st[j]&MD_CODE?'c':st[j]&MD_BOLD?'B':st[j]&MD_ITALIC?'I':'.'; m[e-s]=0;
    printf("%-22s %-7s q%d d%d H%d ind%2d %s\n",b,K[MD_KIND(k)],MD_QUOTE(k),MD_LISTDEPTH(k),LY_Level(i),MD_Indent(k),m);}
  return 0;}
