/* Native Windows 3.0 witness for the PCjr panning prerequisite. */
#define WINVER 0x0300
#include <windows.h>

typedef WORD (FAR PASCAL *READY)(void);
static HFILE result;
static int failed;
static int record(char *item,int yes)
{
    char buf[90];
    UINT n=wsprintf(buf,"%s=%d\r\n",(LPSTR)item,yes);
    if(_lwrite(result,buf,n)!=n || !yes)failed=1;
    return yes;
}
static BOOL move(HDC dc,int x,int y,int expectedX,int expectedY)
{
    int in[2],out[6];
    in[0]=x;in[1]=y;
    if(Escape(dc,0x5860,4,(LPSTR)in,(LPSTR)out)<=0)return FALSE;
    return out[0]==expectedX && out[1]==expectedY &&
           out[2]==320 && out[3]==200 && out[4]==640 && out[5]==400;
}
static unsigned ink(unsigned x,unsigned y)
{
    UINT offset=((y&3)<<13)+((y>>2)*160)+(x>>1);
    BYTE b=*(BYTE FAR *)(0x18000000UL+(DWORD)offset);
    return (x&1)?b&15:b>>4;
}
int PASCAL WinMain(HINSTANCE inst,HINSTANCE prev,LPSTR cmd,int show)
{
    int fault;
    WORD bdaRam;
    HMODULE drv;
    HDC dc;
    READY ready;
    result=_lcreat("C:\\JRWIT.LOG",0);
    if(result==HFILE_ERROR)return 1;
    drv=GetModuleHandle("DISPLAY");
    ready=(READY)GetProcAddress(drv,MAKEINTRESOURCE(514));
    dc=GetDC(0);
    fault=GetPrivateProfileInt("fixture","late",0,"C:\\JRFAULT.INI");
    bdaRam=*(WORD FAR *)0x00400013UL;
    if(record("MATCHED_DRIVER",drv!=0 && ready!=0 && dc!=0) &&
       record("BIOS_CONVENTIONAL_640",bdaRam==640) &&
       record("ACTIVE_RESERVED_PAGE",ready()==0x1800) &&
       record("FULL_SPAN",GetDeviceCaps(dc,HORZRES)==640 && GetDeviceCaps(dc,VERTRES)==400)) {
        ShowCursor(FALSE);
        record("HOME",move(dc,-1,0,0,0));
        record("PAINT_FAR_EDGE",PatBlt(dc,631,395,8,5,WHITENESS));
        record("FAR_EDGE",move(dc,320,200,320,200));
        record("BANKED_PHYSICAL",ink(311,195)==15 && ink(318,199)==15);
        if(fault){
            int request[2],out[6];
            request[0]=request[1]=0;
            record("ADMISSION_LOST",ready()==0);
            record("MOVE_REFUSED",Escape(dc,0x5860,4,(LPSTR)request,(LPSTR)out)==0);
            record("UNCHANGED_CROP",move(dc,-1,0,320,200));
            record("UNCHANGED_SCANOUT",ink(311,195)==15 && ink(318,199)==15);
        }else{
            record("RECHECK_AFTER_MOVE",ready()==0x1800);
            record("HOME_AGAIN",move(dc,0,0,0,0));
            record("PAINT_HOME",PatBlt(dc,14,12,3,4,BLACKNESS) && ink(15,14)==0);
        }
        ShowCursor(TRUE);
    }
    if(dc)ReleaseDC(0,dc);
    record("COMPLETE",!failed);
    _lclose(result);
    ExitWindows(0,0);
    return failed;
}
