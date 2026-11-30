#include <stdlib.h>
#include <string.h>
#include "Quickdraw.h"
#include "Events.h"
#include "Fonts.h"
#include "OSUtils.h"
struct QDGlobals qd;
static short curSize=10;
static unsigned long ticks=0;
void InitGraf(void*p){} void SetPort(GrafPtr p){} void SetRect(Rect*r,short l,short t,short rr,short b){r->left=l;r->top=t;r->right=rr;r->bottom=b;}
void EraseRect(const Rect*r){} void InvertRect(const Rect*r){} void MoveTo(short h,short v){}
void DrawText(const void*t,short f,short n){ volatile char s=0; for(short i=0;i<n;i++) s+=((const char*)t)[f+i]; }
static short curFont; void TextFont(short f){curFont=f;} void TextSize(short s){curSize=s;} void TextFace(short f){}
void GetFontInfo(FontInfo*fi){ fi->ascent=curSize+1; fi->descent=curSize/4+1; fi->leading=0; fi->widMax=curSize; }
short CharWidth(short c){ short b=(short)(curSize*6/10); if(curFont==2||curFont==3||curFont==20||curFont==21||curFont==16) return (short)(b-2+(c%5)); return b; }
void GlobalToLocal(Point*p){} void SetCursor(const Cursor*c){} void InitCursor(void){} void ObscureCursor(void){}
RgnHandle NewRgn(void){ static struct Region*r; return &r; } void UnionRgn(RgnHandle a,RgnHandle b,RgnHandle c){} void DiffRgn(RgnHandle a,RgnHandle b,RgnHandle c){}
void LineTo(short h,short v){} void GetPen(Point*p){p->h=0;p->v=0;} void FrameRect(const Rect*r){} void PaintRect(const Rect*r){} void PaintOval(const Rect*r){} void FrameOval(const Rect*r){} void FillOval(const Rect*r,const Pattern*p){}
short StringWidth(ConstStringPtr s){return s[0]*6;} void DrawString(ConstStringPtr s){} void InvalRect(const Rect*r){}
void OpenPort(GrafPtr p){ static struct Region*v; p->visRgn=&v; } void SetPortBits(const BitMap*b){} void PortSize(short w,short h){} void RectRgn(RgnHandle r,const Rect*b){} void ClipRect(const Rect*r){}
void CopyBits(const BitMap*s,const BitMap*d,const Rect*sr,const Rect*dr,short m,RgnHandle rg){
  /* touch the source rows the real CopyBits would read */
  if (s->baseAddr) { long rows=sr->bottom-sr->top; volatile char x=0; for(long y=0;y<rows;y++) x+=s->baseAddr[(y+sr->top-s->bounds.top)*s->rowBytes + (sr->right-1)/8]; } }
Boolean RealFont(short f,short s){return 1;} void InitFonts(void){}
unsigned long TickCount(void){ return ticks+=7; }
Boolean StillDown(void){ static int n; return (++n%4)!=0; } void GetMouse(Point*p){ p->h=rand()%560-20; p->v=rand()%380-20; }
void SysBeep(short d){}
Ptr NewPtr(Size n){ return n>0? (Ptr)malloc(n):(Ptr)malloc(1); } void DisposePtr(Ptr p){free(p);} void BlockMove(const void*s,void*d,Size n){memmove(d,s,n);}
Handle NewHandle(Size n){ Handle h=malloc(sizeof(Ptr)); *h=malloc(n?n:1); return h;} void HLock(Handle h){} void HUnlock(Handle h){} void DisposeHandle(Handle h){free(*h);free(h);}
char scrap[4096]; long scrapLen;
long ZeroScrap(void){scrapLen=0;return 0;} long PutScrap(long n,ResType t,const void*p){ if(n>4096)n=4096; memcpy(scrap,p,n); scrapLen=n; return 0;}
long GetScrap(Handle h,ResType t,long*o){ free(*h); *h=malloc(scrapLen?scrapLen:1); memcpy(*h,scrap,scrapLen); return scrapLen; }
/* chrome + journal stubs */
#include "chrome.h"
void Chrome_TextChanged(void){} void Chrome_SetSaveState(short s){}
#include "journal.h"
void JR_Op(long p,long o,const char*i,long n){} void JR_Reset(void){}
void GetPort(GrafPtr*p){*p=0;}

Boolean EqualRect(const Rect*a,const Rect*b){return a->top==b->top&&a->left==b->left&&a->bottom==b->bottom&&a->right==b->right;}
Boolean EmptyRect(const Rect*r){return r->bottom<=r->top||r->right<=r->left;}

void PenPat(const Pattern*p){} void PenNormal(void){} void PenMode(short m){}
void Chrome_PastedText(const char *t, long n){}
Boolean Chrome_FooterShown(void){return 0;}
void GetClip(RgnHandle r){} void SetClip(RgnHandle r){} void SectRgn(RgnHandle a, RgnHandle b, RgnHandle c){} void DisposeRgn(RgnHandle r){}
short TextWidth(const void*t,short f,short n){ return (short)(n*6); } void InsetRect(Rect*r,short h,short v){ r->left+=h; r->right-=h; r->top+=v; r->bottom-=v; }
void ScrollRect(const Rect*r,short dh,short dv,RgnHandle u){}
