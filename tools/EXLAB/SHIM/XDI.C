/* EXLAB GDI shim: reports a Tandy display profile and counts drawing work.
 * The program under test imports XDI instead of GDI. Host testing only. */
#define STRICT
#include <windows.h>
#include <string.h>
static int colors=16,planes=4,sw=320,sh=200,lpx=133,lpy=96,ax=61,ay=48,axy=77;
static DWORD calls,pix,mpix,mcalls,texts,objs,last,start; static int pal[16][3]; static int npal;
static HDC mem[16]; static HFILE lf=HFILE_ERROR; static char logname[80];
static int vga[16][3]={{0,0,0},{0,0,128},{0,128,0},{0,128,128},{128,0,0},{128,0,128},{128,128,0},{192,192,192},
 {128,128,128},{0,0,255},{0,255,0},{0,255,255},{255,0,0},{255,0,255},{255,255,0},{255,255,255}};
static void use(int i){int k;for(k=0;k<3;k++)pal[npal][k]=vga[i][k];npal++;}
int FAR PASCAL LibMain(HINSTANCE h,WORD ds,WORD heap,LPSTR cmd){char m[16];int i;
 GetProfileString("exlab","mode","320x200x16",m,sizeof m);GetProfileString("exlab","log","C:\\EXLAB.LOG",logname,sizeof logname);
 sw=m[0]=='1'?160:m[0]=='6'?640:320;for(i=0;m[i];i++);colors=m[i-1]=='6'?16:m[i-1]=='4'?4:2;
 lpx=(sw==320&&colors==16)?133:200;lpy=96;if(!(sw==320&&colors==16)){lpx=200;lpy=96;}
 if(colors==16)for(i=0;i<16;i++)use(i);else if(colors==2){use(0);use(15);}
 else if(sw==640){use(0);use(12);use(10);use(15);}else{use(0);use(11);use(13);use(15);}
 start=last=GetTickCount();if(heap)UnlockData(0);return 1;}
static COLORREF snap(COLORREF c){int i,k,b=0;long d,best=0x7fffffffL,e;int v[3];
 if(c&0xff000000L)return c;v[0]=GetRValue(c);v[1]=GetGValue(c);v[2]=GetBValue(c);
 for(i=0;i<npal;i++){d=0;for(k=0;k<3;k++){e=v[k]-pal[i][k];d+=e*e;}if(d<best){best=d;b=i;}}
 return RGB(pal[b][0],pal[b][1],pal[b][2]);}
static void flush(void){char s[96];int n,i;
 if(lf==HFILE_ERROR){lf=_lcreat(logname,0);if(lf==HFILE_ERROR)return;}
 n=wsprintf(s,"%lu %lu %lu %lu %lu %lu %lu",GetTickCount()-start,calls,pix,mpix,texts,objs,mcalls);for(i=n;i<78;i++)s[i]=' ';s[78]='\r';s[79]='\n';
 _llseek(lf,0L,0);_lwrite(lf,s,80);}
static BITMAPINFO FAR *snapbi(const BITMAPINFO FAR *i,UINT use,HGLOBAL *g);static void drop(HGLOBAL g);
static int ismem(HDC d){int i;for(i=0;i<16;i++)if(mem[i]==d&&d)return 1;return 0;}
static long ab(int v){return v<0?-(long)v:(long)v;}
/* Count one drawing call; only pixels inside the clip box are charged. */
void FAR PASCAL _export _loadds XCOUNT(HDC d,int x,int y,int w,int h,int text){RECT c,r,o;long p=0;
 if(w<0){x+=w;w=-w;}if(h<0){y+=h;h=-h;}
 r.left=x;r.top=y;r.right=x+w;r.bottom=y+h;
 if(ismem(d)){mpix+=(DWORD)w*(DWORD)h;mcalls++;}
 else{if(GetClipBox(d,&c)!=NULLREGION&&IntersectRect(&o,&c,&r))p=(long)(o.right-o.left)*(o.bottom-o.top);calls++;pix+=p;if(text)texts+=text;}flush();}
/* Outlines: the pixel count is known, the position is only used for clipping. */
static void line(HDC d,int x,int y,int w,int h,long n){RECT c,r,o;r.left=x;r.top=y;r.right=x+w+1;r.bottom=y+h+1;if(ismem(d)){mpix+=n;mcalls++;}else{calls++;if(GetClipBox(d,&c)!=NULLREGION&&IntersectRect(&o,&c,&r))pix+=n;}flush();}
#define F FAR PASCAL _export _loadds
int F XGetDeviceCaps(HDC d,int i){switch(i){case HORZRES:return sw;case VERTRES:return sh;case HORZSIZE:return 240;case VERTSIZE:return 180;
 case BITSPIXEL:return 1;case PLANES:return planes;case NUMCOLORS:return colors;case NUMPENS:return colors==16?80:colors==4?20:2;case NUMBRUSHES:return -1;
 case LOGPIXELSX:return lpx;case LOGPIXELSY:return lpy;case ASPECTX:return sw==160?76:sw==640?5:38;case ASPECTY:return sw==640?12:48;case ASPECTXY:return sw==640?13:sw==160?90:61;
 case RASTERCAPS:return GetDeviceCaps(d,i)&~(RC_PALETTE);case SIZEPALETTE:case NUMRESERVED:case COLORRES:return 0;}return GetDeviceCaps(d,i);}
COLORREF F XSetTextColor(HDC d,COLORREF c){return SetTextColor(d,snap(c));}
COLORREF F XSetBkColor(HDC d,COLORREF c){return SetBkColor(d,snap(c));}
COLORREF F XGetNearestColor(HDC d,COLORREF c){return snap(c);}
HPEN F XCreatePen(int s,int w,COLORREF c){objs++;return CreatePen(s,w,snap(c));}
HBRUSH F XCreateSolidBrush(COLORREF c){objs++;return CreateSolidBrush(c);}
HDC F XCreateCompatibleDC(HDC d){HDC m=CreateCompatibleDC(d);int i;objs++;for(i=0;i<16;i++)if(!mem[i]){mem[i]=m;break;}return m;}
BOOL F XDeleteDC(HDC d){int i;for(i=0;i<16;i++)if(mem[i]==d)mem[i]=0;return DeleteDC(d);}
BOOL F XPatBlt(HDC d,int x,int y,int w,int h,DWORD r){XCOUNT(d,x,y,w,h,0);return PatBlt(d,x,y,w,h,r);}
BOOL F XBitBlt(HDC d,int x,int y,int w,int h,HDC s,int a,int b,DWORD r){XCOUNT(d,x,y,w,h,0);return BitBlt(d,x,y,w,h,s,a,b,r);}
BOOL F XStretchBlt(HDC d,int x,int y,int w,int h,HDC s,int a,int b,int c,int e,DWORD r){XCOUNT(d,x,y,w,h,0);return StretchBlt(d,x,y,w,h,s,a,b,c,e,r);}
static void tx(HDC d,int x,int y,LPCSTR s,int n){DWORD e=GetTextExtent(d,s,n);UINT a=GetTextAlign(d);int w=LOWORD(e);if((a&TA_CENTER)==TA_CENTER)x-=w/2;else if(a&TA_RIGHT)x-=w;XCOUNT(d,x,y,w,HIWORD(e),n);}
BOOL F XTextOut(HDC d,int x,int y,LPCSTR s,int n){tx(d,x,y,s,n);return TextOut(d,x,y,s,n);}
BOOL F XExtTextOut(HDC d,int x,int y,UINT o,const RECT FAR *r,LPCSTR s,UINT n,int FAR *w){if((o&ETO_OPAQUE)&&r)XCOUNT(d,r->left,r->top,r->right-r->left,r->bottom-r->top,n);else tx(d,x,y,s,n);return ExtTextOut(d,x,y,o,r,s,n,w);}
BOOL F XLineTo(HDC d,int x,int y){DWORD p=GetCurrentPosition(d);long a=ab(x-(int)LOWORD(p)),b=ab(y-(int)HIWORD(p));{int u=(int)LOWORD(p),v=(int)HIWORD(p);line(d,u<x?u:x,v<y?v:y,(int)a,(int)b,a>b?a:b);}return LineTo(d,x,y);}
BOOL F XRectangle(HDC d,int a,int b,int c,int e){XCOUNT(d,a,b,c-a,e-b,0);return Rectangle(d,a,b,c,e);}
BOOL F XRoundRect(HDC d,int a,int b,int c,int e,int f,int g){XCOUNT(d,a,b,c-a,e-b,0);return RoundRect(d,a,b,c,e,f,g);}
BOOL F XEllipse(HDC d,int a,int b,int c,int e){XCOUNT(d,a,b,c-a,e-b,0);return Ellipse(d,a,b,c,e);}
BOOL F XArc(HDC d,int a,int b,int c,int e,int f,int g,int h,int i){line(d,a,b,c-a,e-b,(long)(c-a)+(e-b));return Arc(d,a,b,c,e,f,g,h,i);}
BOOL F XPie(HDC d,int a,int b,int c,int e,int f,int g,int h,int i){XCOUNT(d,a,b,c-a,e-b,0);return Pie(d,a,b,c,e,f,g,h,i);}
BOOL F XChord(HDC d,int a,int b,int c,int e,int f,int g,int h,int i){XCOUNT(d,a,b,c-a,e-b,0);return Chord(d,a,b,c,e,f,g,h,i);}
static void poly(HDC d,const POINT FAR *p,int n,int fill){int i,l=32767,r=-32767,t=32767,b=-32767;long s=0,a,c;for(i=0;i<n;i++){if(p[i].x<l)l=p[i].x;if(p[i].x>r)r=p[i].x;if(p[i].y<t)t=p[i].y;if(p[i].y>b)b=p[i].y;
 if(i){a=ab(p[i].x-p[i-1].x);c=ab(p[i].y-p[i-1].y);s+=a>c?a:c;}}if(fill)line(d,l,t,r-l,b-t,(long)(r-l+1)*(b-t+1)*2/3);else line(d,l,t,r-l,b-t,s);}
BOOL F XPolygon(HDC d,const POINT FAR *p,int n){poly(d,p,n,1);return Polygon(d,p,n);}
BOOL F XPolyline(HDC d,const POINT FAR *p,int n){poly(d,p,n,0);return Polyline(d,p,n);}
COLORREF F XSetPixel(HDC d,int x,int y,COLORREF c){XCOUNT(d,x,y,1,1,0);return SetPixel(d,x,y,snap(c));}
int F XSetDIBitsToDevice(HDC d,int x,int y,int w,int h,int a,int b,UINT s,UINT n,void FAR *p,BITMAPINFO FAR *i,UINT u){XCOUNT(d,x,y,w,h,0);{HGLOBAL g;int z;BITMAPINFO FAR *q=snapbi(i,u,&g);z=SetDIBitsToDevice(d,x,y,w,h,a,b,s,n,p,q,u);drop(g);return z;}}
int F XStretchDIBits(HDC d,int x,int y,int w,int h,int a,int b,int e,int f,const void FAR *p,BITMAPINFO FAR *i,UINT u,DWORD r){XCOUNT(d,x,y,w,h,0);{HGLOBAL g;int z;BITMAPINFO FAR *q=snapbi(i,u,&g);z=StretchDIBits(d,x,y,w,h,a,b,e,f,p,q,u,r);drop(g);return z;}}

/* Bitmaps look like the Tandy driver's: four one-bit planes, interleaved by row. */
static HBITMAP bm[48];static int bw[48],bh[48];
static int find(HBITMAP b){int i;for(i=0;i<48;i++)if(b&&bm[i]==b)return i;return -1;}
HBITMAP F XCreateCompatibleBitmap(HDC d,int w,int h){HBITMAP b=CreateCompatibleBitmap(d,w,h);int i;objs++;for(i=0;i<48;i++)if(!bm[i]){bm[i]=b;bw[i]=w;bh[i]=h;break;}return b;}
BOOL F XDeleteObject(HGDIOBJ o){int i=find((HBITMAP)o);if(i>=0)bm[i]=0;return DeleteObject(o);}
int F XGetObject(HGDIOBJ o,int n,void FAR *p){int r=GetObject(o,n,p),i=find((HBITMAP)o);BITMAP FAR *b=(BITMAP FAR *)p;if(i>=0&&r>=14){b->bmWidthBytes=((bw[i]+15)/16)*2;b->bmPlanes=4;b->bmBitsPixel=1;}return r;}
static int nearest(COLORREF c,int x,int y){static int th[4][4]={{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}};int v[3],i,k,b=0,t=(th[y&3][x&3]*2-15)*(npal>2?3:8);long d,e,best=0x7fffffffL;
 v[0]=GetRValue(c);v[1]=GetGValue(c);v[2]=GetBValue(c);for(i=0;i<npal;i++){d=0;for(k=0;k<3;k++){e=v[k]-pal[i][k];d+=e*e;}if(d==0){b=i;goto got;}}
 for(i=0;i<npal;i++){d=0;for(k=0;k<3;k++){e=v[k]+t-pal[i][k];d+=e*e;}if(d<best){best=d;b=i;}}
got:for(i=0;i<16;i++)if(vga[i][0]==pal[b][0]&&vga[i][1]==pal[b][1]&&vga[i][2]==pal[b][2])return i;return 0;}
LONG F XGetBitmapBits(HBITMAP b,LONG n,void FAR *p){int i=find(b),x,y,c,k,wb;unsigned char FAR *q=(unsigned char FAR *)p;HDC m;HGDIOBJ o;LONG t;if(i<0)return GetBitmapBits(b,n,p);
 wb=((bw[i]+15)/16)*2;t=(LONG)wb*4*bh[i];if(n<t)return 0;m=CreateCompatibleDC(NULL);o=SelectObject(m,b);if(!o){DeleteDC(m);return 0;}_fmemset(q,0,(unsigned)t);
 for(y=0;y<bh[i];y++)for(x=0;x<bw[i];x++){c=nearest(GetPixel(m,x,y),x,y);for(k=0;k<4;k++)if(c>>k&1)q[(unsigned)(y*4+k)*wb+(x>>3)]|=(unsigned char)(0x80>>(x&7));}
 SelectObject(m,o);DeleteDC(m);return t;}
LONG F XSetBitmapBits(HBITMAP b,DWORD n,const void FAR *p){int i=find(b),x,y,k,c,wb,db;const unsigned char FAR *q=(const unsigned char FAR *)p;HGLOBAL g;unsigned char FAR *o;HDC d;struct{BITMAPINFOHEADER h;RGBQUAD c[16];}bi;
 mpix+=n*2;mcalls++;if(i<0)return SetBitmapBits(b,n,p);wb=((bw[i]+15)/16)*2;db=((bw[i]*4+31)/32)*4;g=GlobalAlloc(GHND,(DWORD)db*bh[i]);if(!g)return 0;o=(unsigned char FAR *)GlobalLock(g);
 for(y=0;y<bh[i]&&(DWORD)(y+1)*4*wb<=n;y++)for(x=0;x<wb;x++){unsigned char a[4];for(k=0;k<4;k++)a[k]=q[(unsigned)(y*4+k)*wb+x];for(k=0;k<4;k++){int z=x*4+k;if(z>=db)break;c=0;{int j;for(j=0;j<4;j++){if(a[j]>>(7-2*k)&1)c|=16<<j;if(a[j]>>(6-2*k)&1)c|=1<<j;}}o[(long)y*db+z]=(unsigned char)c;}}
 _fmemset(&bi,0,sizeof bi);bi.h.biSize=40;bi.h.biWidth=bw[i];bi.h.biHeight=-(LONG)bh[i];bi.h.biPlanes=1;bi.h.biBitCount=4;for(k=0;k<16;k++){bi.c[k].rgbRed=(BYTE)vga[k][0];bi.c[k].rgbGreen=(BYTE)vga[k][1];bi.c[k].rgbBlue=(BYTE)vga[k][2];}
 d=GetDC(NULL);SetDIBits(d,b,0,bh[i],o,(BITMAPINFO FAR *)&bi,DIB_RGB_COLORS);ReleaseDC(NULL,d);GlobalUnlock(g);GlobalFree(g);return (LONG)n;}
/* Answers a real-mode 8088 would give. */
DWORD F XGetVersion(void){return 0x061e0003L;}
/* Wine has no BIOS ROM. With [exlab] rom=FILE, the caller's constant segment F000h is pointed at a 64 KB
 * block that holds that file, so that a program which reads the ROM can be shown on any machine. */
WORD FAR PASCAL AllocCStoDSAlias(WORD);
static void makerom(WORD cs){static int done;char s[80];BYTE FAR *p;WORD sel;DWORD n,i;HFILE f;HGLOBAL g;
 if(done)return;done=1;if(!GetProfileString("exlab","rom","",s,sizeof s))return;
 f=_lopen(s,0);if(f==HFILE_ERROR)return;g=GlobalAlloc(GMEM_FIXED|GMEM_ZEROINIT,65536L);p=(BYTE FAR *)GlobalLock(g);if(!p){_lclose(f);return;}
 sel=HIWORD((DWORD)p);_lread(f,(LPSTR)p,32768U);_lread(f,(LPSTR)MAKELONG(32768U,sel),32768U);_lclose(f);
 n=GetSelectorLimit(cs);p=(BYTE FAR *)MAKELONG(0,AllocCStoDSAlias(cs));
 for(i=4;i+1<n;i++)if(p[i]==0&&p[i+1]==0xF0&&(p[i-1]==0xB8||(p[i-4]==0xC7&&p[i-3]==6))){p[i]=LOBYTE(sel);p[i+1]=HIBYTE(sel);}
}
DWORD F XFLAGS(WORD cs){makerom(cs);return 0x0240L;}
DWORD F XGetFreeSpace(UINT f){return 187392L-(GetTickCount()/64%24)*512;}

/* DIB colours become the nearest screen colour, without dithering. */
static BITMAPINFO FAR *snapbi(const BITMAPINFO FAR *i,UINT use,HGLOBAL *g){int n,k;BITMAPINFO FAR *b;BITMAPINFOHEADER FAR *h=(BITMAPINFOHEADER FAR *)i;COLORREF c;
 *g=0;if(use!=DIB_RGB_COLORS||h->biSize!=40||h->biBitCount>8)return (BITMAPINFO FAR *)i;n=(int)h->biClrUsed;if(!n)n=1<<h->biBitCount;
 *g=GlobalAlloc(GHND,sizeof(BITMAPINFOHEADER)+n*4L);if(!*g)return (BITMAPINFO FAR *)i;b=(BITMAPINFO FAR *)GlobalLock(*g);b->bmiHeader=*h;
 for(k=0;k<n;k++){c=snap(RGB(i->bmiColors[k].rgbRed,i->bmiColors[k].rgbGreen,i->bmiColors[k].rgbBlue));b->bmiColors[k].rgbRed=GetRValue(c);b->bmiColors[k].rgbGreen=GetGValue(c);b->bmiColors[k].rgbBlue=GetBValue(c);}return b;}
static void drop(HGLOBAL g){if(g){GlobalUnlock(g);GlobalFree(g);}}
HBITMAP F XCreateDIBitmap(HDC d,BITMAPINFOHEADER FAR *h,DWORD f,const void FAR *p,BITMAPINFO FAR *i,UINT u){HGLOBAL g;HBITMAP b;BITMAPINFO FAR *q=i?snapbi(i,u,&g):(g=0,i);b=CreateDIBitmap(d,h,f,p,q,u);drop(g);if(b){int k;objs++;for(k=0;k<48;k++)if(!bm[k]){bm[k]=b;bw[k]=(int)h->biWidth;bh[k]=(int)h->biHeight;break;}}return b;}
int F XSetDIBits(HDC d,HBITMAP b,UINT s,UINT n,const void FAR *p,BITMAPINFO FAR *i,UINT u){HGLOBAL g;int r;BITMAPINFO FAR *q=snapbi(i,u,&g);r=SetDIBits(d,b,s,n,p,q,u);drop(g);return r;}
