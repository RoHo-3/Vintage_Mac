#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "editor.h"
#include "textbuf.h"
static char out[4000];
static const char *txt(void){ long n=TB_Len(); TB_Copy(0,n,out); out[n]=0; return out; }
static long caretOf(void){ return Ed_Caret(); }
int main(void){ setvbuf(stdout,0,_IONBF,0);
  static GrafPort win; SetRect(&win.portRect,0,0,512,342);
  assert(Ed_Init(&win));
  const char *a="One fact here.\rAnother line.";
  Ed_SetText(a,strlen(a));
  Ed_SetCaret(13);                       /* after "fact here" */
  Ed_InsertFootnote();
  printf("1: [%s] caret %ld\n", txt(), caretOf());
  assert(!strcmp(txt(),"One fact here[^1].\rAnother line.\r\r[^1]: "));
  assert(caretOf()==TB_Len());
  { const char*n="Source A"; long i; for(i=0;n[i];i++){ EventRecord ev; memset(&ev,0,sizeof ev); ev.what=keyDown; ev.message=n[i]; Ed_Key(&ev);} }
  assert(Ed_JumpFootnote());             /* back to the mark */
  printf("back caret %ld\n", caretOf()); assert(caretOf()==17);
  assert(Ed_JumpFootnote());             /* to the note */
  printf("note caret %ld\n", caretOf()); assert(caretOf()==40);
  Ed_SetCaret(3);
  Ed_InsertFootnote();                   /* second: number 2, notes follow on */
  printf("2: [%s]\n", txt());
  assert(!strcmp(txt(),"One[^2] fact here[^1].\rAnother line.\r\r[^1]: Source A\r[^2]: "));
  Ed_SetCaret(1); assert(!Ed_JumpFootnote());   /* not on a mark */
  /* a word label still works */
  const char *b="See this[^smith].\r\r[^smith]: Smith, p. 4";
  Ed_SetText(b,strlen(b)); Ed_SetCaret(12); assert(Ed_JumpFootnote()); printf("smith caret %ld\n",caretOf());
  assert(caretOf()==29);
  assert(!Ed_InsertFootnote()); Ed_SetCaret(3); assert(Ed_InsertFootnote()); printf("3: [%s]\n", txt()); assert(!strcmp(txt(),"See[^1] this[^smith].\r\r[^smith]: Smith, p. 4\r[^1]: "));
  puts("footnotes ok"); return 0; }
