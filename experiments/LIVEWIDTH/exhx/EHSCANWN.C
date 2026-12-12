/* Stock GDI witness: owned popup client only. No interception or driver call. */
#define WINVER 0x0300
#include <windows.h>
static HFILE lf;
static int good=1;
static void check(LPCSTR tag,int yes)
{
    char s[110];
    int n=wsprintf(s,"%s=%u\r\n",tag,(WORD)(yes!=0));
    if(_lwrite(lf,s,(UINT)n)!=(UINT)n || !yes)good=0;
}
static int driver_entry(void)
{
    HMODULE m=GetModuleHandle("DISPLAY");
    FARPROC a,b;
    HFILE f;
    char s[30];
    int n;
    if(!m)return 0;
    a=GetProcAddress(m,MAKEINTRESOURCE(8));
    b=GetProcAddress(m,"OUTPUT");
    if(!a || a!=b)return 0;
    /* Address only, derived through Win16 loader. Never dereference or
     * call it, do not treat this address as an observed incoming frame. */
    f=_lcreat("C:\\HPENTRY.TXT",0);
    if(f==HFILE_ERROR)return 0;
    n=wsprintf(s,"OUTPUT=%04x:%04x\r\n",HIWORD((DWORD)a),LOWORD((DWORD)a));
    if(_lwrite(f,s,(UINT)n)!=(UINT)n)good=0;
    return _lclose(f)!=HFILE_ERROR;
}

static int marker(LPCSTR name)
{
    HFILE f=_lcreat(name,0);
    int ok;
    if(f==HFILE_ERROR)return 0;
    ok=_lwrite(f,"1",1)==1;
    return _lclose(f)!=HFILE_ERROR && ok;
}
static int wait_go(void)
{
    DWORD start=GetTickCount();
    HFILE f;
    char c;
    int count;
    do {
        f=_lopen("C:\\ARM.DAT",OF_READ);
        if(f==HFILE_ERROR)return 0;
        count=_lread(f,&c,1);
        _lclose(f);
        if(count!=1)return 0;
        if(c=='G')return 1;
    } while(GetTickCount()-start<22000UL);
    return 0;
}
/* CASE 1: nonrectangular FillRgn. CASE 2: stroke-only Ellipse. */
#ifndef EH_CASE
#error test case not selected
#endif
static void isolated_line(HINSTANCE h)
{
    HWND win;
    HDC dc=0;
    HBRUSH brush=0;
#if EH_CASE == 1
    HRGN region=0;
#else
    HBRUSH oldbrush=0;
    HPEN pen=0,oldpen=0;
    int x,y,found=0;
#endif
    BOOL drawn=FALSE;
    win=CreateWindow("STATIC","",WS_POPUP|WS_VISIBLE,40,40,32,16,
                     0,0,h,0);
    if(win)dc=GetDC(win);
#if EH_CASE == 1
    brush=CreateSolidBrush(RGB(0,0,0));
    region=CreateEllipticRgn(5,3,27,13);
    check("OWNED_WINDOW_REGION",win && dc && brush && region);
#else
    brush=(HBRUSH)GetStockObject(NULL_BRUSH);
    pen=CreatePen(PS_SOLID,1,RGB(0,0,0));
    check("OWNED_WINDOW_OUTLINE",win && dc && brush && pen);
    if(good){
        oldpen=(HPEN)SelectObject(dc,pen);
        oldbrush=(HBRUSH)SelectObject(dc,brush);
        check("PEN_NULLBRUSH_SELECTED",oldpen && oldbrush);
    }
#endif
    if(good){
        SetMapMode(dc,MM_TEXT);
        check("WHITE_SEED",PatBlt(dc,0,0,32,16,WHITENESS)!=0 &&
                           GetPixel(dc,16,8)==RGB(255,255,255));
        check("COPY_ROP_SELECTED",SetROP2(dc,R2_COPYPEN)!=0);
        check("MARK_READY",good && marker("C:\\READY.TXT"));
        if(good){
            check("APP_OWNED_GATE",wait_go());
            if(good && marker("C:\\DRAWING.TXT")){
#if EH_CASE == 1
                drawn=FillRgn(dc,region,brush);
#else
                drawn=Ellipse(dc,5,3,27,13);
#endif
                check("MARK_CALL_DONE",marker("C:\\DONE.TXT"));
                check("STOCK_DRAW",drawn!=0);
#if EH_CASE == 1
                check("FILLED_CENTER_AND_WHITE_EXTERIOR",
                      GetPixel(dc,16,8)==RGB(0,0,0) &&
                      GetPixel(dc,3,2)==RGB(255,255,255));
#else
                for(y=2;y<=5;y++)
                    for(x=10;x<=22;x++)
                        if(GetPixel(dc,x,y)==RGB(0,0,0))found=1;
                check("OUTLINE_AND_WHITE_CENTER",
                      found && GetPixel(dc,16,8)==RGB(255,255,255) &&
                      GetPixel(dc,3,2)==RGB(255,255,255));
#endif
            }
            else check("DRAW_GATE_CLOSED",0);
        }
    }
#if EH_CASE == 1
    if(region)check("REGION_FREED",DeleteObject(region)!=0);
    if(brush)check("BRUSH_FREED",DeleteObject(brush)!=0);
#else
    if(oldpen)check("PEN_RESTORED",SelectObject(dc,oldpen)==pen);
    if(oldbrush)check("BRUSH_RESTORED",SelectObject(dc,oldbrush)==brush);
    if(pen)check("PEN_FREED",DeleteObject(pen)!=0);
#endif
    if(dc)check("DC_RELEASED",ReleaseDC(win,dc)!=0);
    if(win)check("WINDOW_CLOSED",DestroyWindow(win)!=0);
}
int PASCAL WinMain(HINSTANCE h,HINSTANCE old,LPSTR args,int show)
{
    (void)args;(void)show;
    if(old)return 1;
    lf=_lcreat("C:\\EHSTOCK.LOG",0);
    if(lf==HFILE_ERROR)return 2;
    check("REAL_WIN3",LOWORD(GetVersion())==3 && !(GetWinFlags()&WF_PMODE));
    check("STOCK_OUTPUT_EXPORT_ONLY",driver_entry());
    isolated_line(h);
    check("WITNESS_PASS",good);
    _lclose(lf);
    ExitWindows(0,0);
    return 0;
}
