/* Same-driver cold geometry on a guarded PCjr; no live switch. */
#define WINVER 0x0300
#include <windows.h>
typedef WORD (FAR PASCAL *Row)(WORD);
typedef WORD (FAR PASCAL *Ink)(WORD,WORD);
typedef WORD (FAR PASCAL *Ready)(void);
static HFILE logf;
static int pass=1;
static struct {
    BITMAPINFOHEADER header;
    RGBQUAD colors[16];
} dib;
static BYTE pixels[8]={255,255,255,255,255,255,255,255};
static void line(char *n,int value)
{
    char s[80];
    UINT bytes=wsprintf(s,"%s=%d\r\n",(LPSTR)n,value);
    if(_lwrite(logf,s,bytes)!=bytes)pass=0;
}
static int check(char *n,int yes)
{
    if(!yes)pass=0;
    line(n,yes!=0);
    return yes;
}
static BOOL dims(HDC dc,int w,int h)
{
    RECT r,desk;
    if(!GetClipBox(dc,&r))return FALSE;
    GetClientRect(GetDesktopWindow(),&desk);
    return GetSystemMetrics(SM_CXSCREEN)==w&&GetSystemMetrics(SM_CYSCREEN)==h&&
        GetDeviceCaps(dc,HORZRES)==w&&GetDeviceCaps(dc,VERTRES)==h&&
        GetDeviceCaps(dc,HORZSIZE)==(w==320?240:480)&&
        GetDeviceCaps(dc,VERTSIZE)==(h==200?180:360)&&
        r.left==0&&r.top==0&&r.right==w&&r.bottom==h&&desk.right==w&&desk.bottom==h&&
        PtVisible(dc,w-1,h-1)&&!PtVisible(dc,w,h-1)&&!PtVisible(dc,w-1,h);
}
static int viewport(HDC dc,int requestX,int requestY,int x,int y,int w,int h)
{
    int in[2],r[6];
    in[0]=requestX;in[1]=requestY;
    return Escape(dc,0x5860,4,(LPSTR)in,(LPSTR)r)>0&&r[0]==x&&r[1]==y&&
          r[2]==320&&r[3]==200&&r[4]==w&&r[5]==h;
}
static int refuse(HDC dc,int x,int y)
{
    int in[2],out[6];
    in[0]=x;in[1]=y;
    return Escape(dc,0x5860,4,(LPSTR)in,(LPSTR)out)==0;
}
static unsigned physical(unsigned x,unsigned y)
{
    WORD off=((y&3)<<13)+(y>>2)*160+(x>>1);
    BYTE b=*(const BYTE FAR *)(0x18000000UL+(DWORD)off);
    return x&1 ? b&15 : b>>4;
}
static BOOL dibSeam(HDC dc)
{
    dib.header.biSize=sizeof(BITMAPINFOHEADER);
    dib.header.biWidth=8;dib.header.biHeight=2;
    dib.header.biPlanes=1;dib.header.biBitCount=4;
    dib.header.biCompression=BI_RGB;dib.header.biClrUsed=16;
    dib.header.biSizeImage=sizeof(pixels);
    dib.colors[15].rgbRed=255;dib.colors[15].rgbGreen=255;dib.colors[15].rgbBlue=255;
    return SetDIBitsToDevice(dc,318,199,8,2,0,0,0,2,pixels,
                   (BITMAPINFO FAR *)&dib,DIB_RGB_COLORS)>0;
}
int PASCAL WinMain(HINSTANCE app,HINSTANCE old,LPSTR cmd,int show)
{
    HMODULE driver;
    Row row;
    Ink ink;
    Ready ready;
    HDC dc,fresh;
    int w,h,fixed,saved;
    COLORREF red=RGB(255,0,0),blue=RGB(0,0,255),white=RGB(255,255,255);
    if(old||GetWinFlags()&WF_PMODE)return 1;
    w=GetPrivateProfileInt("Test","Width",0,"C:\\JRLAY.INI");
    if(w!=320&&w!=640)return 2;
    fixed=w==320;h=fixed?200:400;
    logf=_lcreat("C:\\JRLAY.LOG",0);
    if(logf==HFILE_ERROR)return 3;
    line("WIDTH",w);line("HEIGHT",h);
    driver=GetModuleHandle("DISPLAY");
    ready=(Ready)GetProcAddress(driver,MAKEINTRESOURCE(514));
    row=(Row)GetProcAddress(driver,MAKEINTRESOURCE(516));
    ink=(Ink)GetProcAddress(driver,MAKEINTRESOURCE(517));
    if(!check("SAME_SPLIT_DRIVER",ready&&row&&ink&&row(0xffff)==0x4a42))goto done;
    check("EXACT_PCJR_MODE_PAGE",*(const WORD FAR *)0x00400013UL==640&&
        *(const BYTE FAR *)0x00400049UL==9&&(*(const BYTE FAR *)0x0040008aUL&0x3f)==0x36&&ready()==0x1800);
    check("EMITTED_DESCRIPTORS_AND_FIRST_BAND",row(0)==0x400&&row(199)==0x400);
    check("ACTUAL_SECOND_BAND",row(200)==0x800&&row(399)==0x800);
    check("INVALID_READS_REFUSED",row(400)==0&&row(65534U)==0&&ink(640,200)==0xffff&&ink(0,400)==0xffff);
    dc=GetDC(0);
    if(!check("ACTIVE_HELD_DESCRIPTOR",GetModuleHandle("PROGMAN")&&dc&&dims(dc,w,h)))goto done;
    ShowCursor(FALSE);
    saved=SaveDC(dc);
    IntersectClipRect(dc,318,198,321,201);
    check("HELD_CUSTOM_CLIP",PtVisible(dc,319,199)&&PtVisible(dc,320,200)!=fixed&&!PtVisible(dc,0,0));
    check("RESTORE_HELD_CLIP",saved&&RestoreDC(dc,saved)&&dims(dc,w,h));
    check("HOME_QUERY",viewport(dc,-1,-1,0,0,w,h));
    check("DIB_SEAM",dibSeam(dc)&&GetPixel(dc,319,199)==white&&ink(319,199)==15);
    check("FIRST_BAND_NATIVE_INK",SetPixel(dc,319,199,red)==red&&GetPixel(dc,319,199)==red&&physical(319,199)==12);
    if(fixed){
        check("FIXED_HIDDEN_BAND_UNCHANGED",ink(320,199)==0&&ink(318,200)==0&&ink(320,200)==0);
        SetPixel(dc,320,199,blue);
        SetPixel(dc,319,200,blue);
        check("FIXED_OUTSIDE_INERT",GetPixel(dc,320,199)==0xffffffffUL&&
              GetPixel(dc,319,200)==0xffffffffUL&&ink(320,199)==0&&ink(319,200)==0);
        check("FIXED_PAN_REFUSED",refuse(dc,320,200)&&refuse(dc,0,0)&&viewport(dc,-1,-1,0,0,w,h)&&physical(319,199)==12);
    }else{
        check("FULL_DIB_BOTH_BANDS",GetPixel(dc,320,199)==white&&ink(320,199)==15&&
              GetPixel(dc,318,200)==white&&ink(318,200)==15);
        check("SECOND_BAND_NATIVE_INK",SetPixel(dc,320,200,blue)==blue&&GetPixel(dc,320,200)==blue&&ink(320,200)==9);
        check("FULL_FAR_PAN",viewport(dc,320,200,320,200,w,h)&&viewport(dc,-1,-1,320,200,w,h)&&physical(0,0)==9);
    }
    fresh=GetDC(0);
    check("FRESH_CLIP",fresh&&dims(fresh,w,h));
    if(fresh)ReleaseDC(0,fresh);
    check("HELD_RETAINED",dims(dc,w,h)&&GetPixel(dc,319,199)==red&&row(200)==0x800);
    check("FINAL_ORIGIN",fixed?viewport(dc,-1,-1,0,0,w,h):viewport(dc,0,0,0,0,w,h));
    ShowCursor(TRUE);ReleaseDC(0,dc);
done:
    line("PASS",pass);_lclose(logf);ExitWindows(0,0);return 0;
}
