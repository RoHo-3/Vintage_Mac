/* Links that survive a rename: RL_Rewrite on a small folder tree.
   Book (1) has Chapters (2) and Notes (3); Notes has People (4). */
#include <stdio.h>
#include <string.h>
#include <assert.h>
#define RELINK_HOST_TEST
#include "relink.h"
static const char *kNames[] = { "", "Book", "Chapters", "Notes", "People" };
static const long kParent[] = { 0, 0, 1, 1, 3 };
static Boolean Down(void *c, long dir, const unsigned char *n, long *child){
  for (long i=1;i<5;i++) if (kParent[i]==dir && strlen(kNames[i])==n[0] && !strncasecmp(kNames[i],(const char*)n+1,n[0])) { *child=i; return true; }
  return false; }
static Boolean Up(void *c, long dir, long *p){ if (dir<=1) return false; *p=kParent[dir]; return true; }
static int fails;
static void T(const char *why, long base, long parent, const char *old, const char *nw, Boolean folder, Boolean utf8, const char *in, const char *want, int wantN){
  unsigned char o[40], n[40]; char out[1024]; short ch; RLJob j;
  o[0]=strlen(old); memcpy(o+1,old,o[0]); n[0]=strlen(nw); memcpy(n+1,nw,n[0]);
  j.base=base; j.parent=parent; j.oldName=o; j.newName=n; j.isFolder=folder; j.utf8=utf8; j.down=Down; j.up=Up; j.ctx=0;
  long m=RL_Rewrite(in,strlen(in),out,sizeof out,&j,&ch); out[m<0?0:m]=0;
  if (m<0 || strcmp(out,want) || ch!=wantN){ printf("FAIL %s\n  got  [%s] (%d)\n  want [%s] (%d)\n",why,out,ch,want,wantN); fails++; } }
int main(void){
  /* a chapter renamed; the title page (in Book) links to it */
  T("chapter from title page",1,2,"Chapter 1.md","The Storm.md",0,1,
    "# Book\n\n- [One](Chapters/Chapter%201.md)\n- [Two](Chapters/Chapter%202.md)\n",
    "# Book\n\n- [One](Chapters/The%20Storm.md)\n- [Two](Chapters/Chapter%202.md)\n",1);
  /* from a sibling, with a #part kept, case ignored */
  T("sibling with part",2,2,"Chapter 1.md","Storm.md",0,1,
    "Back to [one](chapter%201.md#the-end) and [one](./Chapter%201.md).",
    "Back to [one](Storm.md#the-end) and [one](./Storm.md).",2);
  /* from deeper, through .. */
  T("through ..",4,2,"Chapter 1.md","Storm.md",0,1,
    "See [it](../../Chapters/Chapter%201.md).","See [it](../../Chapters/Storm.md).",1);
  /* a folder renamed: links through it follow */
  T("folder",1,1,"Notes","Research",1,1,
    "[Ann](Notes/People/Ann.md) [N](Notes/Index.md) [x](Notesy.md)",
    "[Ann](Research/People/Ann.md) [N](Research/Index.md) [x](Notesy.md)",2);
  /* left alone: web links, other folders' namesakes, code-ish, broken */
  T("untouched",1,2,"Chapter 1.md","Storm.md",0,1,
    "[w](https://x.org/Chapter%201.md) [n](Notes/Chapter%201.md) [s](Chapter 1.md) [e]() [Chapter 1.md]",
    "[w](https://x.org/Chapter%201.md) [n](Notes/Chapter%201.md) [s](Chapter 1.md) [e]() [Chapter 1.md]",0);
  /* names with ( ) # and non-ASCII, in a file (UTF-8) and in the app (MacRoman) */
  T("utf8 names",2,2,"Caf\x8E.md","Na\x95ve (draft) #2.md",0,1,
    "[c](Caf%C3%A9.md) [c2](Caf\xC3\xA9.md)",
    "[c](Na\xC3\xAFve%20%28draft%29%20%232.md) [c2](Na\xC3\xAFve%20%28draft%29%20%232.md)",2);
  T("macroman buffer",2,2,"Caf\x8E.md","Th\x8E.md",0,0,
    "[c](Caf\x8E.md)\r[d](Caf%C3%A9.md)","[c](Th\x8E.md)\r[d](Th\x8E.md)",2);
  /* images count too; a link split by a line end doesn't */
  T("image and line end",2,2,"a.md","b.md",0,1,"![p](a.md) [q](a\n.md)","![p](b.md) [q](a\n.md)",1);
  if (fails) { printf("%d failed\n",fails); return 1; }
  puts("relink all pass"); return 0; }
#include <stdlib.h>
Ptr NewPtr(Size n){ return malloc(n>0?n:1); } void DisposePtr(Ptr p){ free(p); } void BlockMove(const void*s,void*d,Size n){ memmove(d,s,n); }
