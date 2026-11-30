#include <stdio.h>
#include <string.h>
#include "chrome.h"
#include "textbuf.h"
extern unsigned long gTick; extern int celCalls; extern long Chrome_TestShown(void);
static GrafPort port;
static void key(char c,int gap){ gTick+=gap; Chrome_KeyPressed(); Chrome_CharTyped((unsigned char)c);
  if(c==8){ long n=TB_Len(); if(n) TB_Replace(n-1,1,"",0);} else TB_Replace(TB_Len(),0,&c,1);
  Chrome_TextChanged(); Chrome_Idle(); }
static void typ(const char*s){ for(;*s;s++) key(*s,6); }
int main(void){
  WindowPtr w=(WindowPtr)&port; port.portRect.right=512; port.portRect.bottom=342;
  TB_Init(4096); const char *pre="Product Guide\rSome opening words here.\r\r";
  TB_Replace(0,0,pre,strlen(pre)); long base=TB_Len();
  Chrome_Init(w); Chrome_ShowSaveDot(); Chrome_SetGoal('w',10);
  typ("one, two, three, four, five, six, seven, eight, nine, ");
  printf("typed nine: %ld\n",Chrome_TestShown());
  for(int k=0;k<40;k++){gTick+=5;Chrome_Idle();}           /* the mouse: a pause */
  printf("after pause: %ld\n",Chrome_TestShown());
  /* select back to the comma after "one" and Delete */
  long a=base+3; TB_Replace(a,TB_Len()-a,"",0);
  gTick+=6; Chrome_KeyPressed(); Chrome_CharTyped(8); Chrome_TextChanged(); Chrome_Idle();
  printf("after Delete: %ld (text: %.*s)\n",Chrome_TestShown(),(int)(TB_Len()-base),"");
  typ(" two, three, ");
  printf("after two, three: %ld, celebrations %d\n",Chrome_TestShown(),celCalls);
  for(int k=0;k<40;k++){gTick+=5;Chrome_Idle();}
  printf("after a pause: %ld, celebrations %d\n",Chrome_TestShown(),celCalls);
  /* replace a selection by typing (no Delete): select back to "one," and type */
  typ("four, five, six, seven, eight, nine, ");          /* 9 words on the page */
  for(int k=0;k<40;k++){gTick+=5;Chrome_Idle();}
  printf("nine again: %ld\n",Chrome_TestShown());
  { long a=base+3; TB_Replace(a,TB_Len()-a,"",0); }       /* the selection goes */
  Chrome_TallyUnsure();                                   /* (main: caret moved) */
  typ(" two, three, ");
  printf("typed over a selection: shown %ld, celebrations %d\n",Chrome_TestShown(),celCalls);
  int bad = celCalls;
  for(int k=0;k<40;k++){gTick+=5;Chrome_Idle();}
  printf("after a pause: %ld, celebrations %d\n",Chrome_TestShown(),celCalls);
  if (bad || celCalls) { puts("FAIL: celebrated early"); return 1; }
  puts("ok");
}
