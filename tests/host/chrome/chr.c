/* chrome.c on the host: a 10-word goal typed through */
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "chrome.h"
#include "textbuf.h"
extern unsigned long gTick; extern int celCalls, goalMetCalls;
extern long ChromeTestWords(void);
static GrafPort port;
int main(void){
  WindowPtr w=(WindowPtr)&port; port.portRect.right=512; port.portRect.bottom=342;
  TB_Init(4096);
  Chrome_Init(w);
  Chrome_SetGoal('w',10);
  int firedAt=0;
  const char *t="one two three four five six seven eight nine ten ";
  for(const char*p=t;*p;p++){
    gTick+=5;                          /* typing fast: never a pause */
    Chrome_KeyPressed();
    Chrome_CharTyped((unsigned char)*p);
    TB_Replace(TB_Len(),0,p,1); Chrome_TextChanged();
    Chrome_Idle();
    if (celCalls && !firedAt) firedAt = (int)(p - t) + 1;
  }
  printf("fired after %d characters of %d (\"%.*s\")\n", firedAt, (int)strlen(t), firedAt, t);
  assert(firedAt == (int)strlen(t));        /* on the space after "ten" */
  printf("celebrations=%d goalMet=%d\n", celCalls, goalMetCalls);
  assert(celCalls==1 && goalMetCalls==1);
  /* idle on: the roll plays out, no second celebration */
  for(int k=0;k<200;k++){ gTick+=5; Chrome_Idle(); }
  assert(celCalls==1);
  /* a 1-minute goal, typed straight through */
  for(int k=0;k<300;k++){ gTick+=5; Chrome_Idle(); }   /* the moment passes */
  Chrome_SetGoal('m',1);
  { int before=celCalls; unsigned long start=gTick; long at=-1;
    for(int k=0;k<1000;k++){ gTick+=5; Chrome_KeyPressed(); Chrome_CharTyped('a'+k%26);
      char c='x'; TB_Replace(TB_Len(),0,&c,1); Chrome_TextChanged(); Chrome_Idle();
      if(celCalls>before && at<0) at=(long)(gTick-start); }
    printf("minute goal fired at %ld ticks (3600 = one minute)\n", at);
    assert(celCalls==before+1 && at>=3600 && at<3620); }
  puts("ok");
  return 0;
}
