/* Host-only Win16 call doubles for EHREAD.C. Requires one 81,920-byte
 * canonical XYRows dump followed by the 32,768-byte packed B800 image.
 * The checks include the actual read path, not a second pixel converter. */
#ifdef NDEBUG
#error Assertions required for the host replay
#endif
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "EHTXN.H"
#define EH_HOST
#define FAR
#define PASCAL
#define LOWORD(x) ((x)&65535U)
typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef int HWND,HDC,HMODULE;
typedef int (*FARPROC)();
typedef const char *LPCSTR;
typedef char *LPSTR;
typedef EH_RECT RECT;
static const char name3[]="@3",name106[]="@106",name108[]="@108";
#define MAKEINTRESOURCE(n) ((n)==3?name3:((n)==106?name106:name108))
#define WF_PMODE 1
#define WF_STANDARD 16
#define WF_ENHANCED 32
enum {TECHNOLOGY,HORZSIZE,VERTSIZE,HORZRES,VERTRES,PLANES,BITSPIXEL,NUMCOLORS};
enum {DT_RASDISPLAY=1,SIMPLEREGION=2,SM_CXSCREEN=0,SM_CYSCREEN=1};
enum {OK,VERSION,PMODE,MODE,DRIVER,NAME,ALIAS,OWNER,NODC,NOTDESK,
      PLANAR,BPP,COLORS,WIDE,TALL,CLIP,INVISIBLE,QUERY,MISSING_WORD,
      OTHER_VIEW,DIVISOR,STRIDE,HEAD,HARDWARE,ROWS,LATE,RELEASE,LAST};
static BYTE shadow[81920],vram[32768];
static int x0,y0,fault,get,drop,queries,calls;
#define EH_MODE() (fault==MODE?8:9)
#define EH_VRAM vram
static int GetVersion(void){return fault==VERSION?0x0103:3;}
static int GetWinFlags(void){return fault==PMODE?WF_PMODE:0;}
static int GetModuleHandle(LPCSTR s){assert(!strcmp(s,"DISPLAY"));return fault!=DRIVER;}
static int GetModuleFileName(HMODULE m,char *p,unsigned n)
{
    const char *s=fault==NAME?"C:\\EXT\\XHPXY.DRV":"C:\\WINDOWS\\SYSTEM\\HPXY.DRV";
    assert(m==1 && strlen(s)<n);strcpy(p,s);return (int)strlen(s);
}
static int lstrcmpi(const char *a,const char *b){return strcmp(a,b);}
static int ctrl(void){abort();}
static int snapshot(unsigned *s)
{
    memset(s,0,8*sizeof(*s));
    s[0]=fault==HARDWARE;s[1]=fault==STRIDE;s[2]=fault==HEAD;
    return 1;
}
static int scan(char *dst,unsigned first,unsigned n)
{
    assert(first<256 && n==1);
    ++calls;
    if(fault==ROWS && first==y0+199U) return 319;
    memcpy(dst,shadow+320U*first,320);
    return 320;
}
static FARPROC GetProcAddress(HMODULE m,LPCSTR s)
{
    assert(m==1);
    if(s==name108 && fault==ALIAS)return ctrl;
    if(s==name3 || !strcmp(s,"CONTROL"))return ctrl;
    if(s==name106 || !strcmp(s,"HPSTATS"))return snapshot;
    if(s==name108 || !strcmp(s,"XYROWS"))return scan;
    abort();
}
static HWND FindWindow(LPCSTR s,LPCSTR title)
{
    assert(!title);return fault==OWNER && !strcmp(s,"XYOverviewControl");
}
static HWND GetDesktopWindow(void){return fault==NOTDESK?0:8;}
static HDC GetDC(HWND w){assert(!w);if(fault==NODC)return 0;++get;return 7;}
static int ReleaseDC(HWND w,HDC d){assert(!w && d==7);++drop;return fault!=RELEASE;}
static int GetDeviceCaps(HDC d,int n)
{
    static const int caps[]={1,480,230,640,256,4,1,16};
    assert(d==7 && n>=0 && n<8);
    if((n==PLANES&&fault==PLANAR)||(n==BITSPIXEL&&fault==BPP)||
       (n==NUMCOLORS&&fault==COLORS)||(n==HORZRES&&fault==WIDE))return 2;
    return caps[n];
}
static int GetSystemMetrics(int n){return n?(fault==TALL?400:256):640;}
static void GetClientRect(HWND w,RECT *r)
{
    assert(w==8);r->left=r->top=0;r->right=640;r->bottom=256;
}
static int GetClipBox(HDC d,RECT *r)
{
    assert(d==7);GetClientRect(8,r);if(fault==CLIP)r->right=320;return 2;
}
static int PtVisible(HDC d,int x,int y)
{
    assert(d==7);return fault!=INVISIBLE && x<640 && y<256;
}
static int Escape(HDC d,int n,int count,char *req,char *dest)
{
    int *q=(int *)req,*r=(int *)dest;
    assert(d==7 && n==0x5860 && count==4 && q[0]==-1 && !q[1]);
    ++queries;
    r[0]=fault==DIVISOR?3:x0;
    if(fault==LATE && queries>1)r[0]=x0==0?8:0;
    r[1]=y0;r[2]=fault==OTHER_VIEW?160:320;r[3]=200;r[4]=640;
    if(fault!=MISSING_WORD)r[5]=256;
    return fault!=QUERY;
}
#include "EHREAD.C"

static void run(int f,int expected)
{
    EH_VIEW v={12,34,56,78};
    fault=f;get=drop=queries=calls=0;
    assert(eh_observe(&v)==expected);
    assert(get==drop && get<=1);
    if(expected) {
        assert(queries==2 && calls==200 && get==1);
        assert(v.x==x0 && v.y==y0 && v.w==640 && v.h==256);
    } else {
        assert(v.w==12 && v.h==34 && v.x==56 && v.y==78);
        if(f==ALIAS || f==OWNER || f==NAME)assert(!get && !queries && !calls);
        if(f==HEAD || f==STRIDE || f==HARDWARE)assert(!calls);
    }
}
int main(int argc,char **argv)
{
    unsigned i,offset;
    assert(argc==3);x0=atoi(argv[1]);y0=atoi(argv[2]);
    assert(fread(shadow,1,sizeof(shadow),stdin)==sizeof(shadow));
    assert(fread(vram,1,sizeof(vram),stdin)==sizeof(vram));
    assert(fgetc(stdin)==EOF && !ferror(stdin));
    run(OK,1);
    for(i=VERSION;i<LAST;i++)run((int)i,0);
    for(i=0;i<4;i++){
        offset=i*8192U+7999U;vram[offset]^=1;run(OK,0);vram[offset]^=1;
        offset=i*8192U+8000U;vram[offset]^=1;run(OK,1);vram[offset]^=1;
    }
    offset=(199U+y0)*320U+(unsigned)x0/8U+39U+240U;
    shadow[offset]^=1;run(OK,0);shadow[offset]^=1;
    run(OK,1);
    printf("EX/HX probe host replay at %d,%d: 64000 pixels matched; %d refusal cases passed.\n",
           x0,y0,LAST-1+5);
    return 0;
}
