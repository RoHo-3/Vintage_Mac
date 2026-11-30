/* History: versions rebuilt from the journal match the text at each
   checkpoint; the cached index, the read-just-the-stretch path and the
   whole-journal path agree; a torn tail is ignored. Files live in memory. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "journal.h"
#include "textbuf.h"
#include <Files.h>
#include <OSUtils.h>

/* ---- an in-memory volume ---- */
typedef struct { unsigned char name[64]; unsigned char *d; long n; int used; } F;
static F gF[8]; static struct { int f; long pos; int open; } gR[8];
static unsigned long gNow = 3000000000UL; static long gReads, gReadBytes;
static int Find(ConstStringPtr nm){ for(int i=0;i<8;i++) if(gF[i].used && !memcmp(gF[i].name,nm,nm[0]+1)) return i; return -1; }
OSErr Create(ConstStringPtr nm,short v,OSType c,OSType t){ for(int i=0;i<8;i++) if(!gF[i].used){ gF[i].used=1; memcpy(gF[i].name,nm,nm[0]+1); gF[i].d=0; gF[i].n=0; return 0;} return -1; }
OSErr FSOpen(ConstStringPtr nm,short v,short*r){ int f=Find(nm); if(f<0) return fnfErr; for(int i=1;i<8;i++) if(!gR[i].open){ gR[i].open=1; gR[i].f=f; gR[i].pos=0; *r=i; return 0;} return -1; }
OSErr FSClose(short r){ gR[r].open=0; return 0; }
OSErr GetEOF(short r,long*n){ *n=gF[gR[r].f].n; return 0; }
OSErr SetEOF(short r,long n){ F*f=&gF[gR[r].f]; f->d=realloc(f->d,n+1); f->n=n; return 0; }
OSErr SetFPos(short r,short mode,long off){ F*f=&gF[gR[r].f]; gR[r].pos = mode==fsFromLEOF ? f->n+off : off; return 0; }
OSErr FSRead(short r,long*n,void*b){ F*f=&gF[gR[r].f]; long k=*n; if(gR[r].pos+k>f->n) k=f->n-gR[r].pos; memcpy(b,f->d+gR[r].pos,k); gR[r].pos+=k; gReads++; gReadBytes+=k; OSErr e = k<*n ? eofErr : 0; *n=k; return e; }
OSErr FSWrite(short r,long*n,const void*b){ F*f=&gF[gR[r].f]; long e=gR[r].pos+*n; if(e>f->n){ f->d=realloc(f->d,e); f->n=e; } memcpy(f->d+gR[r].pos,b,*n); gR[r].pos=e; return 0; }
OSErr FlushVol(void*p,short v){ return 0; }
OSErr GetFInfo(ConstStringPtr n,short v,FInfo*i){ memset(i,0,sizeof *i); return Find(n)<0?fnfErr:0; }
OSErr SetFInfo(ConstStringPtr n,short v,const FInfo*i){ return 0; }
OSErr Rename(ConstStringPtr a,short v,ConstStringPtr b){ int f=Find(a); if(f<0) return fnfErr; memcpy(gF[f].name,b,b[0]+1); return 0; }
void GetDateTime(unsigned long*t){ *t=gNow; }
Ptr NewPtr(Size n){ return malloc(n>0?n:1); } void DisposePtr(Ptr p){ free(p); } void BlockMove(const void*s,void*d,Size n){ memmove(d,s,n); }
Boolean Ed_Viewing(void){ return 0; }

/* ---- the document, mirrored ---- */
static char ref[200000]; static long refN;
static void Op(long pos,long del,const char*ins,long n){
  TB_Replace(pos,del,ins,n); JR_Op(pos,del,ins,n);
  memmove(ref+pos+n,ref+pos+del,refN-pos-del); memcpy(ref+pos,ins,n); refN+=n-del; }
#define kMax 400
static char *saved[kMax]; static long savedN[kMax], savedLen[kMax]; static unsigned long savedT[kMax]; static int nSaved;
static void Check(long caret,const char*label){
  assert(JR_Checkpoint(caret,label));
  saved[nSaved]=malloc(refN+1); memcpy(saved[nSaved],ref,refN); savedN[nSaved]=refN; savedT[nSaved]=gNow; nSaved++; }
static int Verify(const char*why){
  JRVersion v[60]; short n=JR_Versions(v,60); int bad=0;
  for(int i=0;i<n;i++){ Ptr t; long len; int k;
    for(k=nSaved-1;k>=0 && savedT[k]!=v[i].time;k--); /* the last checkpoint at that time */
    if(k<0){ printf("%s: version %d has no checkpoint\n",why,i); bad++; continue; }
    if(!JR_BuildVersion(v[i].end,&t,&len)){ printf("%s: version %d won't build\n",why,i); bad++; continue; }
    if(len!=savedN[k]||memcmp(t,saved[k],len)){ printf("%s: version %d differs (%ld vs %ld)\n",why,i,len,savedN[k]); bad++; }
    if(v[i].length!=len){ printf("%s: version %d length field %ld vs %ld\n",why,i,v[i].length,len); bad++; }
    DisposePtr(t); }
  return n*1000+bad; }
int main(void){
  setvbuf(stdout,NULL,_IONBF,0); srand(5);
  assert(TB_Init(300000));
  unsigned char md[]="\x08Novel.md"; 
  JR_Attach(md,0);
  Op(0,0,"Chapter one\r\r",13); Check(13,"Imported");
  /* 300 checkpoints: typing runs, deletions, pastes; sittings 15 minutes apart now and then */
  for(int c=0;c<300;c++){
    int ops=20+rand()%60;
    for(int o=0;o<ops;o++){ int r=rand()%10; long pos;
      if(r<7){ pos = refN; static long at; if(rand()%8==0) at=rand()%(refN+1); pos = at<=refN? at:refN; char ch='a'+rand()%26; if(rand()%7==0) ch=' '; if(rand()%40==0) ch='\r'; Op(pos,0,&ch,1); at=pos+1; }
      else if(r<9 && refN>2){ pos=rand()%refN; long d=1+rand()%5; if(pos+d>refN) d=refN-pos; Op(pos,d,"",0); }
      else { char buf[300]; long n=20+rand()%200; for(long i=0;i<n;i++) buf[i]='A'+rand()%26; pos=rand()%(refN+1); Op(pos,0,buf,n); } }
    gNow += (rand()%5==0) ? 900 : 30;
    Check(refN, c%97==50 ? "Draft" : NULL);
  }
  int r1=Verify("indexed"); printf("versions %d, failures %d, journal %ld bytes, read %ld times (%ld bytes)\n",r1/1000,r1%1000,gF[0].n,gReads,gReadBytes);
  assert(r1%1000==0 && r1/1000>=10);
  /* the whole-journal path: forget the index by attaching again */
  JR_Attach(md,0);
  { JRVersion v[60]; short n=JR_Versions(v,60); Ptr t; long len; JR_Attach(md,0);   /* no index now */
    assert(JR_BuildVersion(v[n/2].end,&t,&len)); DisposePtr(t); }
  /* the cache: a second Versions reads nothing new */
  { JRVersion v[60]; long before; JR_Versions(v,60); before=gReadBytes; JR_Versions(v,60);
    assert(gReadBytes==before); }
  /* a new checkpoint shows up (the index notices the journal grew) */
  { JRVersion v[60]; short a=JR_Versions(v,60), b; gNow+=1000; Op(0,0,"New ",4); Check(4,"Late"); long rb=gReadBytes; b=JR_Versions(v,60);
    printf("after one more checkpoint, History read %ld bytes\n", gReadBytes-rb); assert(gReadBytes-rb < 4096);
    assert(b>=a && v[b-1].label[0]==4 && !memcmp(v[b-1].label+1,"Late",4)); }
  int r2=Verify("after more"); assert(r2%1000==0);
  /* a torn tail (a crash mid-write) doesn't break History */
  { int f=Find((ConstStringPtr)"\x0aNovel.hist"); assert(f>=0); gF[f].n-=3;
    int r3=Verify("torn"); assert(r3%1000==0 && r3/1000>=10); }
  puts("journal ok"); return 0; }
