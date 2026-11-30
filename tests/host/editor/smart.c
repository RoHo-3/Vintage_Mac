#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "editor.h"
#include "textbuf.h"
static void type(const char *s){ for(;*s;s++){ EventRecord ev; memset(&ev,0,sizeof ev); ev.what=keyDown; ev.message=(unsigned char)*s; Ed_Key(&ev);} }
static void text(char *o){ long n=TB_Len(); TB_Copy(0,n,o); o[n]=0; }
static void expect(const char *typed, const char *want){
  char got[512]; Ed_SetText("",0); type(typed); text(got);
  if(strcmp(got,want)){ printf("FAIL typing [%s]\n  got  ",typed); for(char*p=got;*p;p++) printf(((unsigned char)*p>=0x80)?"<%02X>":"%c",(unsigned char)*p); printf("\n"); assert(0);} }
int main(void){
  static GrafPort win; SetRect(&win.portRect,0,0,512,342); assert(Ed_Init(&win));
  Ed_SetSmart(false);
  expect("\"Hi\" it's -- ...", "\"Hi\" it's -- ...");          /* off: as typed */
  Ed_SetSmart(true);
  expect("\"Hi,\" she said.", "\xD2Hi,\xD3 she said.");
  expect("it's the keeper's", "it\xD5s the keeper\xD5s");
  expect("'quoted'", "\xD4quoted\xD5");
  expect("wait--no", "wait\xD1no");
  expect("and then...", "and then\xC9");
  expect("---", "---");                                       /* a rule stays */
  expect("- item", "- item");                                 /* a bullet stays */
  expect("`a \"b\" -- c`", "`a \"b\" -- c`");                 /* code span stays */
  expect("``` \r\"x\" -- y", "``` \r\"x\" -- y");             /* code block stays */
  expect("x \"y\" `z` \"w\"", "x \xD2y\xD3 `z` \xD2w\xD3");   /* after a span: smart again */
  expect("(\"a\")", "(\xD2" "a\xD3)");
  expect("| a | b |\r| --- | --- |", "| a | b |\r| --- | --- |");   /* tables stay */
  expect("| \"x\" -- y |", "| \"x\" -- y |");
  /* one Undo takes back the whole typing run, including the conversions */
  { char g[64]; Ed_SetSmart(true); Ed_SetText("",0); type("wait--no");
    Ed_Undo(); text(g); assert(!strcmp(g,"wait\xD1"));   /* "no" */
    Ed_Undo(); text(g); assert(!strcmp(g,"wait--"));      /* the swap */
    Ed_Undo(); text(g); assert(g[0]==0);                  /* the typing */
    Ed_SetText("",0); type("so..."); Ed_Undo(); text(g); assert(!strcmp(g,"so..."));
    Ed_SetText("",0); type("\"a\""); Ed_Undo(); text(g); assert(g[0]==0); }
  puts("smart ok"); return 0; }
