#include <stdio.h>
#include <stdlib.h>
#include "editor.h"
#include "textbuf.h"
int main(void){
  static GrafPort win; SetRect(&win.portRect,0,0,512,342);
  srand(9);
  if(!Ed_Init(&win)){puts("init fail");return 1;} Ed_SetSmart(true);
  const char *w="# Mac MD Write 0.01 alpha\r\rThis build adds **live Markdown**: headings at their own sizes, **bold**, *italic* and `code`. Click into a paragraph.\r\r## Things to try\r\r### Heading three\r#### Heading four\r##### Heading five\r###### Heading six\r\rText \x1b""1F600\x1c emoji.";
  Ed_SetText(w,strlen(w));
  const unsigned char keys[]={'-','-','.','.','"','\'','a','[',']','(',')','^','b',' ','#','*','_','`','\r','a','e','i',' ','o','u',' ','*','t',0x08,0x7F,0x1C,0x1D,0x1E,0x1F,0x01,0x04,0x0B,0x0C,0x09,'x','y','z',' '};
  for(int it=0; it<200000; it++){
    EventRecord ev; memset(&ev,0,sizeof ev); ev.when=it*3;
    int r=rand()%100;
    if(r<85){ ev.what=keyDown; ev.message=keys[rand()%sizeof keys]; ev.modifiers=(rand()%4==0?shiftKey:0)|(rand()%6==0?optionKey:0)|(rand()%8==0?cmdKey:0);
      if(ev.modifiers&cmdKey && (ev.message>='a')) ev.modifiers&=~cmdKey;
      Ed_Key(&ev); }
    else if(r<88){ Point p; p.h=rand()%560-20; p.v=rand()%380-20; ev.what=mouseDown; ev.modifiers=rand()%3==0?shiftKey:0; Ed_Click(p,&ev); }
    else if(r<86) Ed_Undo(); else if(r<89) Ed_Redo();
    else if(r<91) Ed_Copy(); else if(r<92) Ed_Cut(); else if(r<95) Ed_Paste();
    else if(r<96) Ed_SelectAll(); else if(r<99) Ed_Idle(); else { if(rand()%2) Ed_SetShowMarks(!Ed_ShowMarks()); else { static const short f[]={0,4,22,2,3,20,21,16}, b[]={9,10,12,14,16,18}; Ed_SetFontChoice(f[rand()%8], b[rand()%6]); } Ed_DrawAll(); }
    if(TB_Len()>20000){ Ed_SelectAll(); Ed_Cut(); }
  }
  printf("editor fuzz ok, %ld chars\n", TB_Len()); return 0; }
