/* Cold-boot checks for one fixed/full ColorPlus backing and presenter. */
#define WINVER 0x0300
#include <windows.h>
typedef WORD (FAR PASCAL *Probe)(WORD);
static HFILE logf;
static int good=1;
static void line(char *k,int v){
    char b[70];int n=wsprintf(b,"%s=%d\r\n",(LPSTR)k,v);
    _lwrite(logf,b,n);
}
static void need(char *k,int v){line(k,v);if(!v)good=0;}
static int raw(char *path){
    HFILE f=_lcreat(path,0);UINT n;
    if(f==HFILE_ERROR)return 0;
    n=_lwrite(f,(void FAR*)0xb8000000L,32768U);
    _lclose(f);return n==32768U;
}
static int dims(HDC dc,int w,int h){
    RECT r,desk;
    GetClipBox(dc,&r);GetClientRect(GetDesktopWindow(),&desk);
    return GetSystemMetrics(SM_CXSCREEN)==w&&GetSystemMetrics(SM_CYSCREEN)==h&&
        GetDeviceCaps(dc,HORZRES)==w&&GetDeviceCaps(dc,VERTRES)==h&&
        r.left==0&&r.top==0&&r.right==w&&r.bottom==h&&desk.right==w&&desk.bottom==h&&
        PtVisible(dc,w-1,h-1)&&!PtVisible(dc,w,h-1)&&!PtVisible(dc,w-1,h);
}
static int pan(HDC dc,int which,int w,int h,int x,int y){
    int in[2],o[6];
    if(which==0){in[0]=0;in[1]=0;}
    else if(which==1){in[0]=320;in[1]=200;}
    else {in[0]=-1;in[1]=-1;}
    return Escape(dc,0x5860,sizeof(in),(LPSTR)in,(LPSTR)o)>0&&
        o[0]==x&&o[1]==y&&o[2]==320&&o[3]==200&&o[4]==w&&o[5]==h;
}
int PASCAL WinMain(HINSTANCE app,HINSTANCE old,LPSTR cmd,int show){
    HMODULE video;
    Probe gate,row;
    HDC dc,fresh;
    int w,h,fixed,state;
    COLORREF red=RGB(255,0,0),blue=RGB(0,0,255);
    if(old||GetWinFlags()&WF_PMODE)return 1;
    w=GetPrivateProfileInt("Test","Expected",0,"C:\\CPGATE.INI");
    if(w!=320&&w!=640)return 2;
    fixed=w==320;h=fixed?200:400;
    logf=_lcreat("C:\\CPGATE.LOG",0);
    if(logf==HFILE_ERROR)return 3;
    line("WIDTH",w);line("HEIGHT",h);
    video=GetModuleHandle("DISPLAY");
    gate=(Probe)GetProcAddress(video,"CpViewportGate");
    row=(Probe)GetProcAddress(video,"CpBackingRow");
    need("IDENTITY",gate&&row&&gate(0)==0x4351&&row(65535U)==0x4355);
    if(!gate||!row)goto done;
    need("NATIVE_CGA_TIMING_BASE",*(volatile BYTE FAR*)0x00400049L==4);
    need("SPLIT_MAP",gate(1)==7);
    need("FIRST_BAND",row(0)==0x400&&row(199)==0x400);
    need("SECOND_BAND",row(200)==0x800&&row(399)==0x800);
    need("INVALID_ROW",row(400)==0&&row(65534U)==0);
    dc=GetDC(0);
    if(!dc){good=0;goto done;}
    need("HELD_CLIP",dims(dc,w,h));
    state=SaveDC(dc);
    IntersectClipRect(dc,318,198,321,201);
    need("HELD_CUSTOM_CLIP",PtVisible(dc,319,199)&&PtVisible(dc,320,200)!=fixed&&!PtVisible(dc,0,0));
    need("RESTORE_CLIP",state&&RestoreDC(dc,state)&&dims(dc,w,h));
    need("HOME",pan(dc,0,w,h,0,0));
    need("FIRST_BAND_INK",SetPixel(dc,319,199,red)==red&&GetPixel(dc,319,199)==red);
    need("RAW_BEFORE",raw("C:\\CPBEFORE.BIN"));
    if(fixed){
        SetPixel(dc,320,200,blue);
        need("FIXED_OUTSIDE",GetPixel(dc,320,200)==0xffffffffUL);
        need("FIXED_NO_PAN",pan(dc,1,w,h,0,0)&&pan(dc,2,w,h,0,0));
    }else{
        need("SECOND_BAND_INK",SetPixel(dc,320,200,blue)==blue&&GetPixel(dc,320,200)==blue);
        need("FULL_FAR_PAN",pan(dc,1,w,h,320,200)&&pan(dc,2,w,h,320,200));
    }
    need("RAW_AFTER",raw("C:\\CPAFTER.BIN"));
    fresh=GetDC(0);
    need("FRESH_CLIP",fresh&&dims(fresh,w,h));
    if(fresh)ReleaseDC(0,fresh);
    need("HELD_RETAINED",dims(dc,w,h)&&GetPixel(dc,319,199)==red&&gate(1)==7);
    need("HOME_AGAIN",pan(dc,0,w,h,0,0));
    ReleaseDC(0,dc);
done:
    line("PASS",good);_lclose(logf);ExitWindows(0,0);return 0;
}
