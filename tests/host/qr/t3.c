#include <stdio.h>
#include <string.h>
typedef unsigned char Boolean; enum{false,true};
#define QR_HOST_TEST
#include "../../../src/qr.c"
int main(){ int lens[]={153,160,170,178,180}; char buf[300]; FILE*g=fopen("w.txt","w");
  for(int i=0;i<5;i++){ strcpy(buf,"https://x.org/"); while((int)strlen(buf)<lens[i]){ size_t l=strlen(buf); buf[l]='A'+(l*7)%26; buf[l+1]=0;}
    short s=QR_Make(buf); for(int sc=4;sc<=8;sc+=4){ char fn[32]; sprintf(fn,"w%d_%d.pgm",i,sc); FILE*f=fopen(fn,"w"); int S=(s+8)*sc; fprintf(f,"P2 %d %d 1\n",S,S);
    for(int y=0;y<S;y++){for(int x=0;x<S;x++) fprintf(f,"%d ",QR_Dark(x/sc-4,y/sc-4)?0:1); fprintf(f,"\n");} fclose(f);}
    fprintf(g,"%s\n",buf); printf("%d -> v%d\n",lens[i],(s-17)/4);} fclose(g);}
