/* Read-only HPXY diagnostic for a disposable, known-good EX/HX guest.
 * No mode or ownership change. Success never authorizes a switch.
 * Build this with EHTXN.C and the Win3.0 SDK, small model (SS == DS). */
#include "EHTXN.H"
#ifndef EH_HOST
#define WINVER 0x0300
#include <windows.h>
#define EH_MODE() (*(volatile const BYTE FAR *)0x00400049UL)
#define EH_VRAM ((volatile const BYTE FAR *)0xb8000000UL)
typedef char EH_WordSize[(sizeof(int)==2 && sizeof(WORD)==2 &&
                         sizeof(FARPROC)==4 && sizeof(LPSTR)==4)?1:-1];
#endif
#ifdef __ia16__
typedef int FAR PASCAL (*EH_STATS)(unsigned FAR *);
typedef int FAR PASCAL (*EH_ROWS)(LPSTR,unsigned,unsigned);
#else
typedef int (FAR PASCAL *EH_STATS)(unsigned FAR *);
typedef int (FAR PASCAL *EH_ROWS)(LPSTR,unsigned,unsigned);
#endif

static FARPROC pair(HMODULE mod,LPCSTR name,WORD ord)
{
    FARPROC f=GetProcAddress(mod,name);
    return f && f==GetProcAddress(mod,MAKEINTRESOURCE(ord)) ? f : 0;
}

/* Require the existing HPXY name and all three named+ordinal aliases.
 * This filters lookalikes, not a substitute for a pinned guest or for
 * the separately named capability in a future transaction driver. */
static int same_module(HMODULE mod)
{
    char path[144];
    int n,i,start=0;
    if(!mod || GetModuleHandle("DISPLAY")!=mod) return 0;
    n=GetModuleFileName(mod,path,sizeof(path));
    if(n<8 || n>=(int)sizeof(path)) return 0;
    path[n]=0;
    for(i=0;i<n;i++) {
        if(!path[i]) return 0;
        if(path[i]=='\\' || path[i]==':') start=i+1;
    }
    return n-start==8 && !lstrcmpi(path+start,"HPXY.DRV");
}
static int idle(void)
{
    return !FindWindow("XTPan",0) && !FindWindow("XYOverviewControl",0) &&
           !FindWindow("CGAPan",0) && !FindWindow("CGASlide",0);
}
static int box(const RECT *r)
{
    return !r->left && !r->top && r->right==EH_W_FULL && r->bottom==EH_H_FULL;
}
static int frame(HDC dc,HWND desk,EH_STATS stats,EH_VIEW *view)
{
    int in[2],out[6],i;
    unsigned st[8];
    RECT r;
    if(EH_MODE()!=9 || !idle() || !desk || GetDesktopWindow()!=desk ||
       GetDeviceCaps(dc,TECHNOLOGY)!=DT_RASDISPLAY ||
       GetDeviceCaps(dc,HORZRES)!=EH_W_FULL || GetDeviceCaps(dc,VERTRES)!=EH_H_FULL ||
       GetDeviceCaps(dc,HORZSIZE)!=480 || GetDeviceCaps(dc,VERTSIZE)!=230 ||
       GetDeviceCaps(dc,PLANES)!=4 || GetDeviceCaps(dc,BITSPIXEL)!=1 ||
       GetDeviceCaps(dc,NUMCOLORS)!=16 ||
       GetSystemMetrics(SM_CXSCREEN)!=EH_W_FULL || GetSystemMetrics(SM_CYSCREEN)!=EH_H_FULL)
        return 0;
    r.left=r.top=r.right=r.bottom=-1;
    GetClientRect(desk,&r);
    if(!box(&r)) return 0;
    r.left=r.top=r.right=r.bottom=-1;
    if(GetClipBox(dc,&r)!=SIMPLEREGION || !box(&r) ||
       !PtVisible(dc,0,0) || !PtVisible(dc,639,255) ||
       PtVisible(dc,640,255) || PtVisible(dc,639,256)) return 0;
    for(i=0;i<6;i++) out[i]=-1;
    in[0]=-1;in[1]=0;
    if(Escape(dc,0x5860,4,(LPSTR)in,(LPSTR)out)<=0 ||
       out[2]!=EH_W_FIXED || out[3]!=EH_H_FIXED ||
       out[4]!=EH_W_FULL || out[5]!=EH_H_FULL) return 0;
    view->x=out[0];view->y=out[1];view->w=out[4];view->h=out[5];
    if(!eh_view_valid(view)) return 0;
    for(i=0;i<8;i++) st[i]=0xffffU;
    /* Software presentation: hardware enable, byte bias and start are
     * all zero even when the logical origin is nonzero. */
    if(stats(st)!=1 || st[0] || st[1] || st[2]) return 0;
    return 1;
}

/* Verify one 320-pixel crop of a 640-pixel planar scanline. Plane
 * significance is R,G,B,I, while packed native nibbles are I,R,G,B.
 * The visible software presenter occupies four separate 8192-byte banks. */
static int raster(EH_ROWS rows,const EH_VIEW *view)
{
    static BYTE row[320];
    volatile const BYTE FAR *video=EH_VRAM;
    unsigned y,off,col,last,bit,packed;
    for(y=0;y<200;y++) {
        if(rows((LPSTR)row,view->y+y,1)!=320) return 0;
        off=((y&3U)<<13)+(y>>2)*160U;
        col=(unsigned)view->x>>3;
        last=col+40;
        for(;col<last;col++) {
            packed=0;
            for(bit=128;bit;bit>>=1) {
                packed=(packed<<4) | ((row[col]&bit)?4U:0U) |
                       ((row[col+80]&bit)?2U:0U) | ((row[col+160]&bit)?1U:0U) |
                       ((row[col+240]&bit)?8U:0U);
                if(bit&0x55U) {
                    if((unsigned)video[off++]!=packed) return 0;
                    packed=0;
                }
            }
        }
    }
    return 1;
}

int eh_observe(EH_VIEW *out)
{
    HMODULE driver;
    HWND desk;
    HDC dc;
    EH_VIEW a,b;
    FARPROC rows,stats,control;
    int ok;
    if(!out || LOWORD(GetVersion())!=3 ||
       (GetWinFlags() & (WF_PMODE|WF_STANDARD|WF_ENHANCED)) || EH_MODE()!=9) return 0;
    driver=GetModuleHandle("DISPLAY");
    if(!same_module(driver) || !idle()) return 0;
    control=pair(driver,"CONTROL",3);
    stats=pair(driver,"HPSTATS",106);
    rows=pair(driver,"XYROWS",108);
    if(!control || !stats || !rows || rows==stats || control==rows || control==stats) return 0;
    desk=GetDesktopWindow();
    if(!desk) return 0;
    dc=GetDC(0);
    if(!dc) return 0;
    ok=frame(dc,desk,(EH_STATS)stats,&a) &&
       raster((EH_ROWS)rows,&a) &&
       same_module(driver) && control==pair(driver,"CONTROL",3) &&
       stats==pair(driver,"HPSTATS",106) && rows==pair(driver,"XYROWS",108) &&
       frame(dc,desk,(EH_STATS)stats,&b) && a.x==b.x && a.y==b.y;
    if(!ReleaseDC(0,dc) || !ok) return 0;
    *out=a;
    return 1;
}

#ifndef EH_HOST
int PASCAL WinMain(HINSTANCE inst,HINSTANCE old,LPSTR cmd,int show)
{
    EH_VIEW v;
    (void)inst;(void)cmd;(void)show;
    return old || !eh_observe(&v) ? 1 : 0;
}
#endif
