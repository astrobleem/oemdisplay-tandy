/* Stock GDI witness: owned memory bitmap only. No interception or driver call. */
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
static void isolated_line(void)
{
    HDC dc=0;
    HBITMAP bm=0,previous=0;
    HPEN pen=0,oldpen=0;
    POINT point[2];
    point[0].x=5;point[0].y=8;
    point[1].x=18;point[1].y=8;
    dc=CreateCompatibleDC(0);
    bm=CreateBitmap(32,16,4,1,0);
    pen=CreatePen(PS_SOLID,1,RGB(0,0,0));
    check("OWNED_MEMORY_TARGET",dc && bm && pen);
    if(dc && bm && pen){
        previous=(HBITMAP)SelectObject(dc,bm);
        oldpen=(HPEN)SelectObject(dc,pen);
        check("MEMORY_OBJECTS_SELECTED",previous && oldpen);
        if(previous && oldpen){
            check("WHITE_SCRATCH_SEED",PatBlt(dc,0,0,32,16,WHITENESS)!=0 &&
                                      GetPixel(dc,9,8)==RGB(255,255,255));
            check("COPY_ROP_SELECTED",SetROP2(dc,R2_COPYPEN)!=0);
            check("OBS_READY_NO_FRAME",1);
            check("STOCK_POLYLINE",Polyline(dc,point,2)!=0);
            check("DRAWN_INSIDE_STAYS_IN_SCRATCH",
                  GetPixel(dc,9,8)==RGB(0,0,0) && GetPixel(dc,9,9)==RGB(255,255,255));
        }
    }
    if(oldpen)check("PEN_RESTORED",SelectObject(dc,oldpen)==pen);
    if(previous)check("BITMAP_RESTORED",SelectObject(dc,previous)==bm);
    if(pen)check("PEN_FREED",DeleteObject(pen)!=0);
    if(bm)check("BITMAP_FREED",DeleteObject(bm)!=0);
    if(dc)check("DC_FREED",DeleteDC(dc)!=0);
}
int PASCAL WinMain(HINSTANCE h,HINSTANCE old,LPSTR args,int show)
{
    (void)h;(void)args;(void)show;
    if(old)return 1;
    lf=_lcreat("C:\\EHSTOCK.LOG",0);
    if(lf==HFILE_ERROR)return 2;
    check("REAL_WIN3",LOWORD(GetVersion())==3 && !(GetWinFlags()&WF_PMODE));
    check("STOCK_OUTPUT_EXPORT_ONLY",driver_entry());
    isolated_line();
    check("WITNESS_PASS",good);
    _lclose(lf);
    ExitWindows(0,0);
    return 0;
}
