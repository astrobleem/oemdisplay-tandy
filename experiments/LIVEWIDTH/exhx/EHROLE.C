#define WINVER 0x0300
#include <windows.h>
#include "EHCMD.H"

int PASCAL WinMain(HINSTANCE h,HINSTANCE old,LPSTR args,int show)
{
    int stage;
    HFILE f;
    char s[140];
    UINT n;
    (void)h;(void)args;(void)show;
    if(old)return 1;
    f=_lcreat("C:\\EHROLE.LOG",0);
    if(f==HFILE_ERROR)return 2;
    stage=(LOWORD(GetVersion())==3 && !(GetWinFlags()&WF_PMODE))?eh_role_probe():11;
    if(!stage)
        n=(UINT)wsprintf(s,"REAL_WIN3=1\r\nEHCMD_WORDS=524288\r\nEHCMD_INKS=256\r\nEHCMD_NULLS=2\r\nPASS=1\r\n");
    else
        n=(UINT)wsprintf(s,"FAILED_STAGE=%d\r\nPASS=0\r\n",stage);
    if(_lwrite(f,s,n)!=n)stage=12;
    _lclose(f);
    ExitWindows(0,0);
    return stage!=0;
}
