/* Emulator-only B800 same-backed cold and viewport fixture. */
#define WINVER 0x0300
#include <windows.h>
typedef WORD(FAR PASCAL *Ready)(void);
static HFILE logf;
static int pass=1;
static void row(char *name,int yes){
    char s[100];UINT n=wsprintf(s,"%s=%d\r\n",(LPSTR)name,yes);
    if(_lwrite(logf,s,n)!=n)pass=0;
}
static int check(char *name,int yes){
    row(name,yes!=0);if(!yes)pass=0;return yes;
}
static int dims(HDC dc,int w,int h){
    RECT box,desk;
    GetClientRect(GetDesktopWindow(),&desk);
    return GetDeviceCaps(dc,HORZRES)==w&&GetDeviceCaps(dc,VERTRES)==h&&
        GetSystemMetrics(SM_CXSCREEN)==w&&GetSystemMetrics(SM_CYSCREEN)==h&&
        GetDeviceCaps(dc,HORZSIZE)==(w==160?240:480)&&
        GetDeviceCaps(dc,VERTSIZE)==(h==200?180:360)&&
        GetClipBox(dc,&box)==SIMPLEREGION&&box.left==0&&box.top==0&&
        box.right==w&&box.bottom==h&&desk.right==w&&desk.bottom==h&&
        PtVisible(dc,w-1,h-1)&&!PtVisible(dc,w,h-1)&&!PtVisible(dc,w-1,h);
}
static int view(HDC dc,int cmdX,int cmdY,int x,int y,int w,int h){
    int q[2],o[6];q[0]=cmdX;q[1]=cmdY;
    return Escape(dc,0x5860,4,(LPSTR)q,(LPSTR)o)>0&&o[0]==x&&o[1]==y&&
        o[2]==160&&o[3]==200&&o[4]==w&&o[5]==h;
}
static int refuse(HDC dc){
    int in[2],out[6];in[0]=160;in[1]=200;
    return Escape(dc,0x5860,4,(LPSTR)in,(LPSTR)out)==0;
}
static unsigned pixel(unsigned x,unsigned y){
    WORD off=((y&1)<<13)+(y>>1)*80+(x>>1);
    BYTE value=*(volatile BYTE FAR *)(0xb8000000UL+(DWORD)off);
    return x&1?value&15:value>>4;
}
static int dump(char *name){
    HFILE f=_lcreat(name,0);UINT result;
    if(f==HFILE_ERROR)return 0;
    result=_lwrite(f,(void FAR*)0xb8000000UL,16384);
    _lclose(f);
    return result==16384;
}
static int cursorTest(HDC dc,int x0,int y0){
    HCURSOR arrow=LoadCursor(0,IDC_ARROW);
    POINT point;
    int ok;
    PatBlt(dc,x0+6,y0+6,54,55,BLACKNESS);
    if(!arrow||!dump("C:\\CUR0.BIN"))return 0;
    SetCursorPos(x0+20,y0+21);
    SetCursor(arrow);
    ShowCursor(TRUE);
    GetCursorPos(&point);
    ok=point.x==x0+20&&point.y==y0+21&&dump("C:\\CUR1.BIN");
    ShowCursor(FALSE);
    return ok&&dump("C:\\CUR2.BIN");
}
int PASCAL WinMain(HINSTANCE h,HINSTANCE old,LPSTR cmd,int show){
    HDC dc=0,fresh=0;
    Ready ready;
    int w,ht,state,x=0,y=0,fixed,depth;
    COLORREF red=RGB(255,0,0),blue=RGB(0,0,255),white=RGB(255,255,255);
    if(old||GetWinFlags()&WF_PMODE)return 1;
    w=GetPrivateProfileInt("Fixture","Width",0,"C:\\YAMTEST.INI");
    if(w!=160&&w!=320)return 2;
    fixed=w==160;ht=fixed?200:400;
    logf=_lcreat("C:\\YAMTEST.LOG",0);
    if(logf==HFILE_ERROR)return 3;
    row("WIDTH",w);row("HEIGHT",ht);
    ready=(Ready)GetProcAddress(GetModuleHandle("DISPLAY"),MAKEINTRESOURCE(516));
    if(!check("ARMED_NATIVE_B800",ready&&ready()==0xb800&&
        *(const WORD FAR*)0x00400013UL==640&&*(const BYTE FAR*)0x00400049UL==4&&
        *(const WORD FAR*)0x00400063UL==0x03d4))goto done;
    dc=GetDC(0);
    if(!check("HELD_AND_DESKTOP",dc&&dims(dc,w,ht)))goto done;
    depth=ShowCursor(FALSE);
    while(depth>=0)depth=ShowCursor(FALSE);
    while(depth<-1)depth=ShowCursor(TRUE);
    state=SaveDC(dc);
    IntersectClipRect(dc,158,198,162,202);
    check("CUSTOM_CLIP",PtVisible(dc,159,199)&&PtVisible(dc,160,200)!=fixed&&!PtVisible(dc,1,1));
    check("RESTORE_CLIP",state&&RestoreDC(dc,state)&&dims(dc,w,ht));
    check("HOME",view(dc,-1,0,0,0,w,ht));
    check("NATIVE_HOME_INK",SetPixel(dc,159,199,red)==red&&GetPixel(dc,159,199)==red&&pixel(159,199)==12);
    if(fixed){
        SetPixel(dc,160,199,blue);SetPixel(dc,159,200,blue);
        check("OFFSCREEN_CLIPPED",GetPixel(dc,160,199)==0xffffffffUL&&GetPixel(dc,159,200)==0xffffffffUL);
        check("FIXED_PAN_REFUSED",refuse(dc)&&view(dc,-1,0,0,0,w,ht)&&pixel(159,199)==12);
    }else{
        check("FAR_LOGICAL_INK",SetPixel(dc,160,200,blue)==blue&&GetPixel(dc,160,200)==blue&&pixel(159,199)==12);
        check("FAR_STROKE",PatBlt(dc,164,204,4,4,WHITENESS)&&GetPixel(dc,165,205)==white);
        x=160;y=200;
        check("XY_CROP",view(dc,160,200,x,y,w,ht)&&view(dc,-1,0,x,y,w,ht)&&pixel(0,0)==9&&pixel(5,5)==15);
    }
    check("CURSOR_ON_CORRECT_VIEW",cursorTest(dc,x,y));
    fresh=GetDC(0);
    check("FRESH_AND_HELD",fresh&&dims(fresh,w,ht)&&dims(dc,w,ht));
    if(fresh)ReleaseDC(0,fresh);
    check("HOME_RESTORED", (fixed?view(dc,-1,0,0,0,w,ht):view(dc,0,0,0,0,w,ht))&&pixel(159,199)==12&&ready()==0xb800);
    check("ORIGINAL_HELD",dims(dc,w,ht)&&GetPixel(dc,159,199)==red);
    ReleaseDC(0,dc);
done:
    check("PASS",pass);
    _lclose(logf);ExitWindows(0,0);return 0;
}
