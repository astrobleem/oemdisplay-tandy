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
static void isolated_line(HINSTANCE h)
{
    HWND win;
    HDC dc=0;
    HPEN pen=0,oldpen=0;
    POINT pt[2];
    pt[0].x=5;pt[0].y=8;
    pt[1].x=18;pt[1].y=8;
    win=CreateWindow("STATIC","",WS_POPUP|WS_VISIBLE,40,40,32,16,
                     0,0,h,0);
    if(win)dc=GetDC(win);
    pen=CreatePen(PS_SOLID,1,RGB(0,0,0));
    check("OWNED_WINDOW_TARGET",win && dc && pen);
    if(dc && pen){
        SetMapMode(dc,MM_TEXT);
        oldpen=(HPEN)SelectObject(dc,pen);
        check("PEN_SELECTED",oldpen!=0);
        if(oldpen){
            check("WHITE_SEED",PatBlt(dc,0,0,32,16,WHITENESS)!=0 &&
                               GetPixel(dc,9,8)==RGB(255,255,255));
            check("COPY_ROP_SELECTED",SetROP2(dc,R2_COPYPEN)!=0);
            check("MARK_READY",good && marker("C:\\READY.TXT"));
            if(good){
                check("APP_OWNED_GATE",wait_go());
                if(good && marker("C:\\DRAWING.TXT")){
                    check("STOCK_POLYLINE",Polyline(dc,pt,2)!=0);
                    check("STROKE_AND_NEIGHBOR",
                          GetPixel(dc,9,8)==RGB(0,0,0) &&
                          GetPixel(dc,9,9)==RGB(255,255,255));
                }
                else check("DRAW_GATE_CLOSED",0);
            }
        }
    }
    if(oldpen)check("PEN_RESTORED",SelectObject(dc,oldpen)==pen);
    if(pen)check("PEN_FREED",DeleteObject(pen)!=0);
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
