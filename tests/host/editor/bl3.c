#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "editor.h"
#include "textbuf.h"
#include "markdown.h"
static void key(int c){EventRecord ev;memset(&ev,0,sizeof ev);ev.what=keyDown;ev.message=c;Ed_Key(&ev);}
static void typ(const char*p){for(;*p;p++)key(*p);}
int main(void){ static GrafPort w; SetRect(&w.portRect,0,0,512,342); Ed_Init(&w);
  const int ks[]={0x08,0x08,0x08,0x1C,0x1D,' ','\r','l','o'}; int found=0;
  for(int t=0;t<200000 && found<5;t++){ srand(t); Ed_SetText("",0); typ(rand()%2?"**love**":"**love** ");
    int n=1+rand()%9, seq[12]; for(int i=0;i<n;i++){seq[i]=ks[rand()%9]; key(seq[i]);}
    /* the caret paragraph: does it look empty while holding text? */
    long c=Ed_Caret(), ps=MD_ParaStart(c), pe=MD_ParaEnd(c); short lv; MD_SetCaret(c); MD_Invalidate();
    const unsigned char*s=MD_Parse(ps,pe,false,&lv); int vis=0; for(long i=0;i<pe-ps;i++) if(!(s[i]&MD_HIDDEN)) vis++;
    if(pe>ps && vis==0){ char b[100]; long L=TB_Len(); TB_Copy(0,L,b); b[L]=0; for(char*p=b;*p;p++) if(*p=='\r')*p='|';
      printf("keys:"); for(int i=0;i<n;i++) printf(" %02x",seq[i]); printf(" -> [%s] caret %ld\n",b,c); found++; } }
  if(!found) puts("none found"); return 0;}
