#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "chrome.h"
#include "textbuf.h"
extern unsigned long gTick; extern int celCalls;
extern long Chrome_TestShown(void);
static GrafPort port;
static void key(char c,int gap){ gTick+=gap; Chrome_KeyPressed(); Chrome_CharTyped((unsigned char)c);
  if(c==8){ long n=TB_Len(); if(n) TB_Replace(n-1,1,"",0);} else TB_Replace(TB_Len(),0,&c,1);
  Chrome_TextChanged(); Chrome_Idle(); }
int main(int argc,char**argv){
  WindowPtr w=(WindowPtr)&port; port.portRect.right=512; port.portRect.bottom=342;
  TB_Init(4096);
  const char *pre="Product Guide\rSome opening words here.\r\r";
  TB_Replace(0,0,pre,strlen(pre));
  Chrome_Init(w); Chrome_ShowSaveDot();
  Chrome_SetGoal('w',10);
  const char *t="one, two, three, four, five, six, seven, eight, nine, ten, ";
  for(const char*p=t;*p;p++){
    int gap = (*p==',') ? 35 : 6;              /* a hesitation at each comma */
    key(*p,gap);
    if(*p==' ') printf("after \"%.*s\": shown %ld, celebrations %d\n",(int)(p-t),t,Chrome_TestShown(),celCalls);
  }
  return 0;
}
