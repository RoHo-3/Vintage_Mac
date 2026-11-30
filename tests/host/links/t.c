#include <stdio.h>
#include <string.h>
typedef unsigned char Boolean; enum{false,true};
#define LINKS_HOST_TEST
static const char *T; long TB_Len(void){return strlen(T);} unsigned char TB_Char(long p){return T[p];}
#include "../../../src/links.c"
static int f=0;
static void at(const char*t,long p,const char*want){char u[64];T=t;short n=Link_At(p,u,64);
 if(!want){ if(n){printf("FAIL %s@%ld got %s\n",t,p,u);f++;} return;}
 if(!n||strcmp(u,want)){printf("FAIL %s@%ld got %s\n",t,p,n?u:"none");f++;}}
static void parts(const char*u,const char*want){char buf[200]="";short a=0;unsigned char s[32];
 while(Link_NextPart(u,&a,s)){strncat(buf,(char*)s+1,s[0]);strcat(buf,"|");}
 if(strcmp(buf,want)){printf("FAIL parts %s got %s\n",u,buf);f++;}}
int main(){
 at("See [Outline](Outline.md) now",5,"Outline.md");
 at("See [Outline](Outline.md) now",0,NULL);
 at("See [Outline](Outline.md) now",24,"Outline.md");
 at("See [Outline](Outline.md) now",26,NULL);
 at("a [x](y.md) b [z](q.md)",15,"q.md");
 at("a [x](y.md)\rb [z](q.md)",3,"y.md");
 at("a [^1] b",3,NULL);
 at("[bad](has space)",2,NULL);
 at("[e]()",1,NULL);
 at("[t](Chapters/Chapter%201.md)",1,"Chapters/Chapter%201.md");
 parts("Chapters/Chapter%201.md","Chapters|Chapter 1.md|");
 parts("../Book.md#top","..|Book.md|");
 parts("./a%2",".|a%2|");   /* "." is a part; Link_Follow skips it */
 parts("a:b/c","|c|");
 parts("#x","");
 printf("web %d %d %d\n",Link_IsWeb("https://x"),Link_IsWeb("Notes/a.md"),Link_IsWeb("a.md#b:c"));
 printf(f?"%d FAIL\n":"all pass\n",f);}
