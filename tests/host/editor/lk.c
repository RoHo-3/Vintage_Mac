#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "editor.h"
#include "textbuf.h"
#include "markdown.h"
int main(void){ setvbuf(stdout,0,_IONBF,0);
  static GrafPort win; SetRect(&win.portRect,0,0,512,342); assert(Ed_Init(&win));
  const char *t="Intro\r\rSee [How To Write Great Articles](https://example.org/a_%28b%29) now.\r\rA [^1] note and [not a link] and [x](no space ok).";
  Ed_SetText(t,strlen(t)); short lvl;
  long ps=7, pe=MD_ParaEnd(ps); const unsigned char *sty=MD_Parse(ps,pe,false,&lvl);
  long L=pe-ps; char buf[200]; TB_Copy(ps,L,buf); buf[L]=0;
  for(long i=0;i<L;i++) putchar(sty[i]&MD_HIDDEN?'.':(sty[i]&MD_LINK?'_':' ')); putchar('\n'); puts(buf);
  assert(sty[4]&MD_HIDDEN); assert(sty[5]&MD_LINK); assert(!(sty[5]&MD_HIDDEN));
  assert(sty[32]&MD_HIDDEN && sty[33]&MD_HIDDEN); assert(!(sty[L-2]&(MD_HIDDEN|MD_LINK)));
  { const unsigned char *s2=MD_Parse(ps,pe,true,&lvl); assert(!(s2[4]&MD_HIDDEN)); assert(s2[4]&MD_MARK); }  /* caret there: shown */
  ps=MD_ParaStart(TB_Len()-1); pe=MD_ParaEnd(ps); sty=MD_Parse(ps,pe,false,&lvl);
  for(long i=0;i<pe-ps;i++) assert(!(sty[i]&MD_LINK) && (i==3) == !!(sty[i]&MD_HIDDEN));   /* [^1] shows [1]; [not a link], url with spaces */
  { const char *f="Note[^ab] and [^] and [^x y] end.\r\r[^ab]: the note.";
    Ed_SetText(f,strlen(f)); ps=0; pe=MD_ParaEnd(ps); sty=MD_Parse(ps,pe,false,&lvl);
    for(long i=0;i<pe-ps;i++) assert((i==5) == !!(sty[i]&MD_HIDDEN));   /* only the ^ of [^ab] */
    ps=MD_ParaStart(TB_Len()-1); pe=MD_ParaEnd(ps); sty=MD_Parse(ps,pe,false,&lvl);
    for(long i=0;i<pe-ps;i++) assert((i==1) == !!(sty[i]&MD_HIDDEN));   /* the note: [ab]: */
    sty=MD_Parse(ps,pe,true,&lvl); for(long i=0;i<pe-ps;i++) assert(!(sty[i]&MD_HIDDEN));   /* caret: all shown */
    puts("footnotes ok"); }
  puts("links ok");
  return 0; }
