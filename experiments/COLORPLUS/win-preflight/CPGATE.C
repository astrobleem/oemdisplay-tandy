/* Win3.0 real-mode disposable ColorPlus viewport preflight witness. */
#define WINVER 0x0300
#include <windows.h>
typedef WORD (FAR PASCAL *Gate)(WORD);
static HFILE logf;
static int good=1;
static int PASCAL pane(int x,int y){
    int args[2],out[6];
    HDC h=GetDC(0);
    BOOL ok;
    args[0]=x;args[1]=y;
    ok=Escape(h,0x5860,sizeof(args),(LPSTR)args,(LPSTR)out)>0;
    ReleaseDC(0,h);
    return ok&&out[0]==x&&out[1]==y&&out[2]==320&&out[3]==200&&out[4]==640&&out[5]==400;
}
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
static int metric(HDC h){return GetSystemMetrics(SM_CXSCREEN)==640 &&
    GetSystemMetrics(SM_CYSCREEN)==400 && GetDeviceCaps(h,HORZRES)==640 &&
    GetDeviceCaps(h,VERTRES)==400;}
int PASCAL WinMain(HINSTANCE h,HINSTANCE old,LPSTR cmd,int show){
    HMODULE video;
    Gate gate;
    HDC dc;
    int i,expected,want;
    COLORREF left=RGB(255,255,255),right=RGB(255,0,0);
    if(old||GetWinFlags()&WF_PMODE)return 1;
    expected=GetPrivateProfileInt("Test","Expected",7,"C:\\CPGATE.INI");
    logf=_lcreat("C:\\CPGATE.LOG",0);
    if(logf==HFILE_ERROR)return 2;
    video=GetModuleHandle("DISPLAY");
    gate=(Gate)GetProcAddress(video,"CpViewportGate");
    need("IDENTITY",gate && gate(0)==0x4351);
    if(!gate)goto done;
    dc=GetDC(0);
    if(!dc)goto done;
    need("BEFORE_SIZE",metric(dc));
    need("CLIP",PtVisible(dc,639,399) && !PtVisible(dc,640,400));
    need("PIX_A",SetPixel(dc,319,199,left)==left);
    need("PIX_B",SetPixel(dc,320,200,right)==right);
    need("CORNER",pane(320,200));
    need("RAW_BEFORE",raw("C:\\CPBEFORE.BIN"));
    for(i=0;i<8;i++){
        want=gate(1);line("GATE",want);if(want!=expected)good=0;
    }
    need("UNKNOWN_REFUSED",gate(2)==0 && gate(65535U)==0);
    need("RAW_AFTER",raw("C:\\CPAFTER.BIN"));
    need("AFTER_SIZE",metric(dc));
    need("RETAINED",GetPixel(dc,319,199)==left && GetPixel(dc,320,200)==right);
    need("HOME",pane(0,0));
    need("STILL_RETAINED",GetPixel(dc,319,199)==left && GetPixel(dc,320,200)==right);
    ReleaseDC(0,dc);
done:
    line("PASS",good);
    _lclose(logf);
    ExitWindows(0,0);
    return good?0:3;
}
