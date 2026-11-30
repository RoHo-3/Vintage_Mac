/* Image placeholders: away from the cursor an image line is one layout
   line (drawn as a placeholder); with the cursor in it, the Markdown. */
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "editor.h"
#include "textbuf.h"
#include "layout.h"
int main(void){
  static GrafPort win; SetRect(&win.portRect,0,0,512,342); assert(Ed_Init(&win));
  const char *t = "Intro\r\r![A very long description of a harbour at dawn, with boats, gulls and the lighthouse beyond the breakwater](Pictures/harbour.png)\r\rEnd";
  Ed_SetText(t, strlen(t));
  Ed_Select(0, 0); Ed_DrawAll();
  long img = LY_LineOf(8);
  assert(LY_Image(img));
  assert(LY_LineOf(strlen(t) - 1) == img + 2);          /* one line, unwrapped */
  Ed_Select(10, 10);                                    /* the cursor in it */
  assert(!LY_Image(LY_LineOf(10)));
  assert(LY_LineOf(strlen(t) - 1) > img + 2);           /* the Markdown wraps */
  Ed_Select(1, 1);                                      /* away again */
  assert(LY_Image(img) && LY_LineOf(strlen(t) - 1) == img + 2);
  Ed_SelectAll(); Ed_DrawAll();                         /* selected: drawn */
  Ed_SetShowMarks(true);                                /* markers on: Markdown */
  Ed_Select(0, 0); assert(!LY_Image(img));
  Ed_SetShowMarks(false);
  Ed_Select(0, 0); assert(LY_Image(img));
  puts("images ok"); return 0; }
