/* Views (Help, a version) keep layouts: what comes back is exactly what a
   fresh wrap gives, on the way in (the same text again) and on the way out. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <assert.h>
#include "editor.h"
#include "textbuf.h"
#include "layout.h"
#include "markdown.h"
static long snapN; static long snapS[4000]; static int snapP[4000];
static void Snap(void){ snapN = LY_Count(); for (long i=0;i<snapN;i++){ snapS[i]=LY_Start(i); snapP[i]=LY_Level(i)*8+LY_IsParaStart(i)*2+LY_Table(i)+LY_Image(i)*4; } }
static int Same(void){ if (LY_Count()!=snapN) return 0; for (long i=0;i<snapN;i++) if (LY_Start(i)!=snapS[i] || LY_Level(i)*8+LY_IsParaStart(i)*2+LY_Table(i)+LY_Image(i)*4!=snapP[i]) return 0; return 1; }
int main(void){
  static GrafPort win; SetRect(&win.portRect,0,0,512,342); assert(Ed_Init(&win));
  static char live[60000], help[20000]; long n = 0, h = 0; FILE *f;
  f = fopen("golden/samples/guide.md","r"); if (!f) f = fopen("tests/host/golden/samples/guide.md","r"); assert(f);
  n = fread(live,1,sizeof live,f); fclose(f); for (long i=0;i<n;i++) if (live[i]=='\n') live[i]='\r';
  for (int k=0;k<40;k++) h += sprintf(help+h, "- **Command %d** `Cmd-%c`: what it does, with **bold** and a [link](Other.md) to wrap past the edge of the column.\r", k, 'A'+k%26);
  Ed_SetText(live, n); Ed_Select(1234, 1234); Ed_DrawAll();
  MD_Invalidate(); LY_Rebuild(); Snap();                       /* the live layout */
  assert(Ed_ViewText(help, h, 0));
  { long c = LY_Count(); MD_Invalidate(); LY_Rebuild(); assert(LY_Count() == c); Snap(); }   /* help, fresh */
  Ed_ViewEnd();
  assert(Ed_ViewText(help, h, 0));  assert(Same());             /* help again: from the kept layout */
  Ed_ViewEnd();
  { long a, b; Ed_SelRange(&a, &b); assert(a == 1234 && b == 1234); }
  Snap(); MD_Invalidate(); LY_Rebuild(); assert(Same());        /* the live one put back = a fresh wrap */
  Ed_SetShowMarks(true);                                        /* markers on: the kept help layout is stale */
  assert(Ed_ViewText(help, h, 0)); Snap(); MD_Invalidate(); LY_Rebuild(); assert(Same());
  Ed_ViewEnd(); Snap(); MD_Invalidate(); LY_Rebuild(); assert(Same());
  Ed_SetShowMarks(false);
  puts("views ok"); return 0; }
