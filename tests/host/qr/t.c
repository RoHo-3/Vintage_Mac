#include <stdio.h>
#include <string.h>
typedef unsigned char Boolean; enum{false,true};
#define QR_HOST_TEST
#include "../../../src/qr.c"
int main(int argc,char**argv){
  const char *t[]={"https://github.com/RoHo-3/Vintage_Mac/issues","a","HELLO",
    "https://en.wikipedia.org/wiki/Macintosh_SE/30",
    "https://www.example.com/a/rather/long/path/to/some/article?with=query&and=more",
    "https://archive.org/details/some-very-long-identifier-for-a-vintage-mac-manual-scan-1989-edition-complete",
    "https://example.com/" "0123456789012345678901234567890123456789012345678901234567890123456789012345678901234567890123456789012345678901234567890123456789012345678901234567890123456789012345678901234567890",
    NULL};
  for(int i=0;t[i];i++){ short n=QR_Make(t[i]); char fn[32]; sprintf(fn,"q%d.pgm",i);
    FILE*f=fopen(fn,"w"); int S=(n+8)*6; fprintf(f,"P2 %d %d 1\n",S,S);
    for(int y=0;y<S;y++){for(int x=0;x<S;x++){int mx=x/6-4,my=y/6-4; fprintf(f,"%d ",QR_Dark(mx,my)?0:1);} fprintf(f,"\n");}
    fclose(f); printf("%d %d %d\n",i,n,(int)strlen(t[i])); }
  printf("toolong=%d\n", QR_Make("https://example.com/" "0123456789012345678901234567890123456789012345678901234567890123456789012345678901234567890123456789012345678901234567890123456789012345678901234567890123456789012345678901234567890123456789"));
}
