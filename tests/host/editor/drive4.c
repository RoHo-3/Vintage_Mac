#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "editor.h"
#include "textbuf.h"
#include "layout.h"
static long st[40000]; static short lv[40000]; static unsigned char bk[40000];
static int lastop,lastkey,lastmod; static char before[4000]; static long blen,bcaret;
static void check(int it){
  long n=LY_Count(); if(n>40000) return;
  for(long i=0;i<n;i++){st[i]=LY_Start(i);lv[i]=LY_Level(i);bk[i]=LY_Block(i);}
  LY_Rebuild();
  if(LY_Count()!=n){printf("op %d key %x mod %x caret %ld before [%s]\n",lastop,lastkey,lastmod,bcaret,before); printf("it %d: count %ld vs %ld\n",it,n,LY_Count());exit(1);}
  for(long i=0;i<n;i++) if(st[i]!=LY_Start(i)||lv[i]!=LY_Level(i)||bk[i]!=LY_Block(i)){
    char b[300]; long a=LY_Start(i>2?i-2:0), e=TB_Len()<a+200?TB_Len():a+200; TB_Copy(a,e-a,b); b[e-a]=0;
    for(char*p=b;*p;p++) if(*p=='\r')*p='|';
    printf("op %d key %x mod %x caret %ld before [%s]\n",lastop,lastkey,lastmod,bcaret,before); printf("it %d line %ld: start %ld/%ld lv %d/%d blk %02x/%02x\n  [%s]\n",it,i,st[i],LY_Start(i),lv[i],LY_Level(i),bk[i],LY_Block(i),b);exit(1);}
}
int main(int argc,char**argv){
  static GrafPort win; SetRect(&win.portRect,0,0,512,342);
  srand(argc>1?atoi(argv[1]):5);
  if(!Ed_Init(&win)){puts("init fail");return 1;}
  const char *w="# Title\r> quote\r> > deep\r- one\r  - two\r1. first\r- [ ] task\r- [x] done\r---\rText\r===\r```\rcode *x*\r```\rline\\\rnext";
  Ed_SetText(w,strlen(w));
  const unsigned char keys[]={'a',' ',' ','>','-','-','*','1','.','[',']','(',')','x','=','`','`','`','\\','#','~','\r','\r',0x08,0x08,0x7F,0x1C,0x1D,0x1E,0x1F,0x01,0x09};
  int iters=argc>2?atoi(argv[2]):60000;
  for(int it=0; it<iters; it++){
    EventRecord ev; memset(&ev,0,sizeof ev); ev.when=it*3;
    int r=rand()%100; blen=TB_Len(); TB_Copy(0,blen,before); before[blen]=0; for(char*q=before;*q;q++) if(*q=='\r')*q='|'; bcaret=Ed_Caret(); lastop=r;
    if(r<88){ ev.what=keyDown; ev.message=keys[rand()%sizeof keys]; ev.modifiers=(rand()%5==0?shiftKey:0)|(rand()%10==0?optionKey:0); lastkey=ev.message; lastmod=ev.modifiers;
      Ed_Key(&ev); }
    else if(r<91){ Point p; p.h=rand()%560-20; p.v=rand()%380-20; ev.what=mouseDown; Ed_Click(p,&ev); }
    else if(r<93) Ed_Undo(); else if(r<94) Ed_Redo();
    else if(r<96) Ed_Cut(); else if(r<98) Ed_Paste();
    else if (r<99) { static const short f[]={0,1,2,3,6,'b','n','t','q'}; if(rand()%3==0) Ed_SelectAll(); Ed_BlockFormat(f[rand()%9]); }
    else { Ed_SetShowMarks(!Ed_ShowMarks()); }
    check(it);
    if(TB_Len()>3000){ Ed_SelectAll(); Ed_Cut(); Ed_SetText(w,strlen(w)); }
  }
  printf("block fuzz ok, %ld chars\n", TB_Len()); return 0; }
