/* Export: plain text, RTF and Fountain from one document. */
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "textbuf.h"
#include "markdown.h"
#include "export.h"
static char out[20000]; static int fails;
static void Set(const char *t){ TB_Replace(0, TB_Len(), t, strlen(t)); MD_Invalidate(); }
static void Show(const char *s){ for(;*s;s++) putchar(*s=='\r'?'/':*s); }
static void Is(const char *why, char fmt, const char *want){
  long n = EX_Convert(fmt, out, sizeof out - 1); out[n < 0 ? 0 : n] = 0;
  if (n < 0 || strcmp(out, want)) { printf("FAIL %s\n  got  [", why); Show(out); printf("]\n  want ["); Show(want); printf("]\n"); fails++; } }
static void Has(const char *why, char fmt, const char *part){
  long n = EX_Convert(fmt, out, sizeof out - 1); out[n < 0 ? 0 : n] = 0;
  if (n < 0 || !strstr(out, part)) { printf("FAIL %s: no [", why); Show(part); printf("] in ["); Show(out); printf("]\n"); fails++; } }
int main(void){
  setvbuf(stdout, NULL, _IONBF, 0);
  TB_Init(20000);
  Set("# The Keeper\r\rIt was **dark** and *cold*, a `lamp` ~~lit~~.\r\r- one\r  - two\r1. first\r2. second\r- [ ] todo\r- [x] done\r\r> quoted\r\r---\r\r```\rcode *here*\r```\r\r| a | b |\r| - | - |\r\r![Harbour](h.png)\r\rSee [the map](Map.md) and [site](https://x.org/a).\rWord[^1] and \\*stars\\*.\r\r[^1]: A note.");
  Is("plain", kExPlain,
    "The Keeper\r\rIt was dark and cold, a lamp lit.\r\r\245 one\r  \245 two\r1. first\r2. second\r[ ] todo\r[x] done\r\r    quoted\r\r* * *\r\rcode *here*\r\r| a | b |\r| - | - |\r\r[Image: Harbour]\r\rSee the map and site (https://x.org/a).\rWord[1] and *stars*.\r\r[1]: A note.\r");
  Has("rtf header", kExRTF, "{\\rtf1\\mac");
  Has("rtf heading", kExRTF, "\\pard\\sb240\\b\\fs40 The Keeper\\plain");
  Has("rtf bold", kExRTF, "It was \\b dark\\b0  and \\i cold\\i0 , a \\f1 lamp\\f0  \\strike lit\\strike0 .");
  Has("rtf bullet", kExRTF, "\\li360\\fi-360 \\bullet\\tab one");
  Has("rtf nested", kExRTF, "\\li720\\fi-360 \\bullet\\tab two");
  Has("rtf quote", kExRTF, "\\li720 quoted");
  Has("rtf code", kExRTF, "\\f1\\fs20 code *here*");
  Has("rtf link", kExRTF, "See \\ul the map\\ulnone  and \\ul site\\ulnone  (https://x.org/a).");
  Has("rtf end", kExRTF, "}\r");
  Set("Caf\x8E {brace} back\\\\slash");
  Has("rtf escapes", kExRTF, "Caf\\'8e \\{brace\\} back\\\\slash");
  Set("Title\r===\r\rBody");
  Is("setext", kExPlain, "Title\r\rBody\r");
  Set("# Night Shift\r\r= Logline: a guard.\r\rINT. MUSEUM - NIGHT\r\rCaf\x8E.");
  Is("fountain", kExFountain, "Title: Night Shift\n\n= Logline: a guard.\n\nINT. MUSEUM - NIGHT\n\nCaf\xC3\xA9.\n");
  Set("# Night Shift\rAuthor: Ana Ruiz\rDraft date: 1 Dec\r\rINT. HALL - DAY");
  Is("fountain title page", kExFountain, "Title: Night Shift\nAuthor: Ana Ruiz\nDraft date: 1 Dec\n\nINT. HALL - DAY\n");
  Set("# Night Shift\r\rJOHN: Hello.\rThen more.");
  Is("fountain not keys", kExFountain, "Title: Night Shift\n\nJOHN: Hello.\nThen more.\n");
  Set("");
  Is("empty", kExPlain, "");
  if (fails) { printf("%d failed\n", fails); return 1; }
  puts("export all pass"); return 0; }
