#include <stdio.h>
#include <string.h>
typedef unsigned char Boolean; enum{false,true};
#define QR_HOST_TEST
#include "../../../src/qr.c"
int main(){ int lens[]={110,140,170,213}; char buf[300];
  for(int i=0;i<4;i++){ int n=lens[i]; strcpy(buf,"https://x.org/"); while((int)strlen(buf)<n){ size_t l=strlen(buf); buf[l]='a'+l%26; buf[l+1]=0;}
    short s=QR_Make(buf); char fn[32]; sprintf(fn,"v%d.pgm",i); FILE*f=fopen(fn,"w"); int S=(s+8)*5; fprintf(f,"P2 %d %d 1\n",S,S);
    for(int y=0;y<S;y++){for(int x=0;x<S;x++) fprintf(f,"%d ",QR_Dark(x/5-4,y/5-4)?0:1); fprintf(f,"\n");} fclose(f);
    FILE*g=fopen("v.txt","a"); fprintf(g,"%s\n",buf); fclose(g); printf("len %d -> %d modules (v%d)\n",n,s,(s-17)/4); }
  strcpy(buf,"https://x.org/"); while(strlen(buf)<214){ size_t l=strlen(buf); buf[l]='b'; buf[l+1]=0;}
  printf("214 chars -> %d (0 = too long)\n", QR_Make(buf)); }
