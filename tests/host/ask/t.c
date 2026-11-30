/* "How do I…": everyday questions find the right command. */
#include <stdio.h>
#include <string.h>
#define ASK_HOST_TEST
#include "ask.h"
typedef struct { const char *name, *keys, *help; } C;
static const C kC[] = {
#define X(n,k,h) { n, k, h },
#include "cmds.inc"
};
static int fails;
static void T(const char *q, const char *want){
  AskQuery a; int n = sizeof kC / sizeof kC[0], best = -1, bs = 0;
  if (!Ask_Parse(q, strlen(q), &a)) { printf("FAIL [%s]: no words\n", q); fails++; return; }
  for (int i = 0; i < n; i++) {
    if (strstr(kC[i].keys, "history") && strstr(kC[i].name, "Version")) continue;   /* only while viewing one */
    if (!strcmp(kC[i].name, "Back to Now")) continue;
    int s = Ask_Score(&a, kC[i].name, kC[i].keys, kC[i].help); if (s > bs) { bs = s; best = i; } }
  if (best < 0 || strcmp(kC[best].name, want)) { printf("FAIL [%s]: %s, want %s\n", q, best < 0 ? "nothing" : kC[best].name, want); fails++; } }
int main(void){
  T("how do I make something bold", "Bold");
  T("How do I add a footnote?", "Insert Footnote");
  T("how do i put in a table", "Insert Table");
  T("make a heading", "Heading 1");
  T("how can I see old versions", "History\xC9");
  T("back up my files", "History\xC9");
  T("how do I make the text bigger", "Bigger Text");
  T("make the text smaller", "Smaller Text");
  T("start a novel", "New Book");
  T("write a screenplay", "New Script");
  T("set a word goal", "Focus for Words\xC9");
  T("how do i search and replace", "Find\xC9");
  T("make a checklist", "Task List");
  T("how do I add a placeholder", "Insert TK");
  T("how do I quit", "Quit");
  T("see the markdown symbols", "Show Markdown");
  T("report a bug", "About Mac MD Write\xC9");
  T("how many words have I written", "Stats for Writers\xC9");
  T("change the font", "Next Font");
  T("make a bulleted list", "Bulleted List");
  T("go to a chapter", "Go to Section\xC9");
  T("hide the word count", "Show Word Count");
  T("link to another document", "Follow Link");
  T("strike out text", "Strikethrough");
  T("open a document", "Library\xC9");
  T("set a timer", "Focus for Minutes\xC9");
  T("undo a mistake", "Undo");
  T("export as rtf", "Export as RTF\xC9");
  T("how do i save a copy as plain text", "Export as Plain Text\xC9");
  T("combine my chapters into one file", "Export Writing as One File\xC9");
  if (fails) { printf("%d failed\n", fails); return 1; }
  puts("ask all pass"); return 0; }
