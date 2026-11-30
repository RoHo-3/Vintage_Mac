#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "textbuf.h"
#include "markdown.h"
int main(void){ static GrafPort w; SetRect(&w.portRect,0,0,512,342); Ed_Init(&w);
  const char*t[]={"## Title ##","## Title##","## Title ##   ","## ##","### C# notes",0};
  for(int i=0;t[i];i++){ short lv; Ed_SetText(t[i],strlen(t[i])); MD_SetCaret(-1);
    const unsigned char*s=MD_Parse(0,strlen(t[i]),false,&lv); printf("%-16s lv=%d [",t[i],lv);
    for(int k=0;t[i][k];k++) putchar((s[k]&MD_HIDDEN)?'.':t[i][k]); printf("]\n"); }
  return 0;}
