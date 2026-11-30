#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "textbuf.h"
#include "layout.h"
static short W(char c, short size){ short b=size*6/10; return (short)(b-2+((unsigned char)c%5)); }
int main(void){ static GrafPort w; SetRect(&w.portRect,0,0,512,342); Ed_Init(&w);
  const char *t="Morning came grey and slow. Ada wrote the night's entries in her careful hand: lamp lit 6:42, wind NE 15 knots, visibility good, no vessels in distress. Then, after a pause, a line she had never written before.";
  Ed_SetText(t,strlen(t)); Ed_SetFontChoice(20,12);
  long n=LY_Count(), bad=0, maxw=0, minw=9999;
  for(long l=0;l<n;l++){ long a=LY_Start(l), b=LY_End(l); short px=0;
    for(long p=a;p<b;p++) px+=W(TB_Char(p),12);
    long q=b; while(q>a && TB_Char(q-1)==' ') { px-=W(' ',12); q--; }   /* hanging spaces */
    if(px>420) bad++; if(px>maxw) maxw=px; if(l<n-1 && px<minw) minw=px; }
  printf("lines=%ld  widest=%ld  narrowest(non-last)=%ld  over 420: %ld\n",n,maxw,minw,bad);
  return bad!=0; }
