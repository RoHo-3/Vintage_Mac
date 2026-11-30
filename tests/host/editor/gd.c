#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "textbuf.h"
#include "layout.h"
#include "markdown.h"
int main(void){ static GrafPort w; SetRect(&w.portRect,0,0,512,342); Ed_Init(&w);
  static char t[20000]; FILE*f=fopen("/tmp/guide.txt","rb"); long n=fread(t,1,sizeof t,f); fclose(f);
  Ed_SetText(t,n); Ed_SetCaret(TB_Len());
  static const char *K[]={"plain","bullet","ordered","task","done","rule","syntax","code"};
  long last=-1;
  for(long i=0;i<LY_Count();i++){ long s0=LY_Start(i); long ps=MD_ParaStart(s0); if(ps==last) continue; last=ps; long pe=MD_ParaEnd(ps);
    char b[60]; long L=pe-ps<50?pe-ps:50; TB_Copy(ps,L,b); b[L]=0; unsigned char k=LY_Block(i);
    if(pe>ps) printf("H%d %-7s q%d d%d | %s\n",LY_Level(i),K[MD_KIND(k)],MD_QUOTE(k),MD_LISTDEPTH(k),b); }
  return 0;}
