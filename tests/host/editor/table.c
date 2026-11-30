/* Tables: Insert Table, Tab / Shift-Tab, Return, and a row typed by hand. */
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "editor.h"
#include "textbuf.h"
static void key(unsigned char c, short mods){ EventRecord ev; memset(&ev,0,sizeof ev); ev.what=keyDown; ev.message=c; ev.modifiers=mods; Ed_Key(&ev); }
static void type(const char *s){ for(;*s;s++) key((unsigned char)*s,0); }
static char g[1024];
static const char *text(void){ long n=TB_Len(); TB_Copy(0,n,g); g[n]=0; return g; }
static void show(const char *why,const char *want){ char*p; printf("FAIL %s\n  want [",why); for(p=(char*)want;*p;p++) putchar(*p=='\r'?'/':*p); printf("]\n  got  ["); text(); for(p=g;*p;p++) putchar(*p=='\r'?'/':*p); printf("]\n"); }
static void is(const char *why,const char *want){ if(strcmp(text(),want)){ show(why,want); assert(0);} }
static void sel(const char *why,long a,long b){ long s,e; Ed_SelRange(&s,&e); if(s!=a||e!=b){ printf("FAIL %s: sel %ld-%ld, want %ld-%ld\n",why,s,e,a,b); assert(0);} }
static void setc(const char *t,long at){ Ed_SetText(t,strlen(t)); Ed_Select(at,at); }
int main(void){
  setvbuf(stdout,NULL,_IONBF,0); static GrafPort win; SetRect(&win.portRect,0,0,512,342); assert(Ed_Init(&win));
  Ed_SetSmart(true);

  /* Insert Table in an empty document: first header selected */
  setc("",0); Ed_InsertTable();
  is("insert empty","| Column | Column |\r| --- | --- |\r|   |   |");
  sel("insert selects header",2,8);
  type("Plant"); is("type over header","| Plant | Column |\r| --- | --- |\r|   |   |");
  key(0x09,0); sel("tab to header 2",10,16);
  type("Water");
  key(0x09,0); sel("tab skips delimiter, into body",34,34);  /* inside "|   |" */
  type("Fern");
  key(0x09,0); type("Daily");
  is("filled","| Plant | Water |\r| --- | --- |\r| Fern  | Daily  |");
  key(0x09,0);   /* past the last cell: a new row */
  is("tab adds row","| Plant | Water |\r| --- | --- |\r| Fern  | Daily  |\r|   |   |");
  type("Ivy"); key(0x0D,0);   /* Return: another row */
  is("return adds row","| Plant | Water |\r| --- | --- |\r| Fern  | Daily  |\r| Ivy  |   |\r|   |   |");
  key(0x0D,0);   /* Return on the empty row: out of the table */
  is("return on empty ends","| Plant | Water |\r| --- | --- |\r| Fern  | Daily  |\r| Ivy  |   |\r");
  type("After"); is("plain text after","| Plant | Water |\r| --- | --- |\r| Fern  | Daily  |\r| Ivy  |   |\rAfter");

  /* Shift-Tab goes back, over the delimiter, and stays at the first cell */
  setc("| a | b |\r| - | - |\r| c | d |",22);   /* in "c" */
  key(0x09,shiftKey); sel("shift-tab up to header b",6,7);
  key(0x09,shiftKey); sel("shift-tab to a",2,3);
  key(0x09,shiftKey); sel("shift-tab at the first cell stays",2,3);
  is("shift-tab changes nothing","| a | b |\r| - | - |\r| c | d |");

  /* typed by hand: Return on the header and the delimiter is plain */
  setc("",0); type("| a | b |\r| --- | --- |\r");
  is("hand header","| a | b |\r| --- | --- |\r");
  type("| c | d |\r"); is("body return makes a row","| a | b |\r| --- | --- |\r| c | d |\r|   |   |");
  type("| e | f |"); is("a typed bar takes the empty row","| a | b |\r| --- | --- |\r| c | d |\r| e | f |");

  /* Return before the first bar: a plain line break */
  setc("| a | b |\r| - | - |\r| c | d |",20); key(0x0D,0);
  is("return at row start","| a | b |\r| - | - |\r\r| c | d |");

  /* Insert Table mid-line, and above words */
  setc("Words here",5); Ed_InsertTable();
  is("insert mid-line","Words here\r\r| Column | Column |\r| --- | --- |\r|   |   |");
  setc("Above\r\rBelow",7); Ed_InsertTable();
  is("insert above words","Above\r\r| Column | Column |\r| --- | --- |\r|   |   |\r\rBelow");
  setc("Above\rBelow",6); Ed_InsertTable();
  is("insert under a line","Above\r\r| Column | Column |\r| --- | --- |\r|   |   |\r\rBelow");
  Ed_Undo(); is("one undo takes it back","Above\rBelow");

  /* not a table: Tab and Return as before */
  setc("> | q |",7); key(0x0D,0); is("quote continues","> | q |\r> ");
  setc("plain",5); key(0x09,0); is("tab in text","plain    ");
  /* smart typography stays out of rows */
  setc("",0); type("| \"x\" -- y |"); is("no smart in rows","| \"x\" -- y |");
  /* escaped bar is not a cell edge */
  setc("| a \\| b | c |",2); key(0x09,0); sel("escaped bar",11,12);
  puts("tables ok"); return 0; }
