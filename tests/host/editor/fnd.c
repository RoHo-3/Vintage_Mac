/* find, replace and version viewing: the editor's side */
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "editor.h"
#include "textbuf.h"
extern Boolean Ed_Init(WindowPtr);
static unsigned char P[64];
static const unsigned char *ps(const char *c){ P[0]=strlen(c); memcpy(P+1,c,P[0]); return P; }
static void text(char *out){ long n=TB_Len(); TB_Copy(0,n,out); out[n]=0; }
int main(void){
  static GrafPort port; WindowPtr w=(WindowPtr)&port; port.portRect.right=512; port.portRect.bottom=342;
  assert(Ed_Init(w));
  const char *t="The Keeper kept the keeper's key.\rNo keepers here.";
  Ed_SetText(t,strlen(t));
  long before;
  unsigned char pat[64]; memcpy(pat,ps("keeper"),7);
  assert(Ed_CountMatches(pat,0,&before)==3 && before==0);
  long a=Ed_FindFrom(pat,0,1); assert(a==4);
  long b=Ed_FindFrom(pat,a+6,1); fprintf(stderr,"a=%ld b=%ld\n",a,b); assert(b==20);
  long c=Ed_FindFrom(pat,b+6,1); assert(c==37);
  assert(Ed_FindFrom(pat,c+6,1)==4);            /* wraps */
  assert(Ed_FindFrom(pat,4,-1)==37);            /* backward wraps */
  assert(Ed_CountMatches(pat,20,&before)==3 && before==1);
  assert(Ed_FindFrom(ps("zzz"),0,1)==-1);
  /* replace the current selection */
  Ed_Select(20,26); unsigned char rep[64]; memcpy(rep,ps("warden"),7);
  Ed_ReplaceSelection(rep);
  char buf[256]; text(buf); assert(strstr(buf,"the warden's key"));
  Ed_Undo(); text(buf); assert(!strcmp(buf,t));
  /* replace all: one edit, one undo */
  memcpy(rep,ps("guard"),6);
  assert(Ed_ReplaceAll(pat,rep)==3);
  text(buf); assert(!strcmp(buf,"The guard kept the guard's key.\rNo guards here."));
  Ed_Undo(); text(buf); assert(!strcmp(buf,t));
  Ed_Redo(); text(buf); assert(!strcmp(buf,"The guard kept the guard's key.\rNo guards here."));
  Ed_Undo();
  /* view a version: live text, caret and undo kept */
  Ed_Select(5,9);
  const char *old="The Keeper kept the keeper's key.\rAn older second line.";
  assert(Ed_ViewText(old,strlen(old),1) && Ed_Viewing());
  text(buf); assert(!strcmp(buf,old));
  assert(Ed_ViewDiffs()==1);                    /* the second paragraph differs */
  Ed_ReplaceSelection(rep); text(buf); assert(!strcmp(buf,old));   /* read only */
  Ed_Undo(); text(buf); assert(!strcmp(buf,old));                  /* undo blocked */
  assert(Ed_ReplaceAll(pat,rep)==0);
  const char *older="Just one line.";
  assert(Ed_ViewText(older,strlen(older),1));     /* step to another version */
  text(buf); assert(!strcmp(buf,older)); assert(Ed_ViewDiffs()==1);
  Ed_ViewEnd(); assert(!Ed_Viewing());
  text(buf); assert(!strcmp(buf,t));
  long s,e; Ed_SelRange(&s,&e); assert(s==5&&e==9);
  Ed_Redo(); text(buf); assert(!strcmp(buf,"The guard kept the guard's key.\rNo guards here."));  /* undo history intact */
  Ed_SetTopInset(20); Ed_SetHighlight(pat); Ed_DrawAll(); Ed_SetHighlight(NULL); Ed_SetTopInset(0);
  /* TK mode: capital TK standing alone, not "Atkins" or "tk" */
  { const char *k="TK one. Atkins, tk, (TK) and TKO. TK";
    Ed_SetText(k,strlen(k)); Ed_SetMatchTK(1);
    long bf; assert(Ed_CountMatches(ps("TK"),0,&bf)==3);
    long x=Ed_FindFrom(ps("TK"),1,1); assert(x==21);
    assert(Ed_FindFrom(ps("TK"),x+2,1)==34);
    assert(Ed_FindFrom(ps("TK"),35,1)==0);       /* wraps */
    Ed_SetMatchTK(0); assert(Ed_CountMatches(ps("tk"),0,&bf)==6); }
  puts("find ok");
  return 0; }
