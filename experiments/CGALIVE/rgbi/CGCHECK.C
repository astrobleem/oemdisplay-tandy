/* Disposable 86Box-only witness. Raw reads are not for a physical CGA. */
#include "CGLOCK.H"
typedef WORD (FAR PASCAL *Probe)(WORD);
static int raw(char *path){
    HFILE f=_lcreat(path,0);UINT n;
    if(f==HFILE_ERROR)return 0;
    n=_lwrite(f,(void FAR*)0xb8000000L,16000U);
    _lclose(f);return n==16000U;
}
static int screenDims(HDC dc,int w,int h){
    RECT r,desk;
    GetClipBox(dc,&r);GetClientRect(GetDesktopWindow(),&desk);
    return GetSystemMetrics(SM_CXSCREEN)==w&&GetSystemMetrics(SM_CYSCREEN)==h&&
        GetDeviceCaps(dc,HORZRES)==w&&GetDeviceCaps(dc,VERTRES)==h&&
        GetDeviceCaps(dc,HORZSIZE)==w*3/2&&GetDeviceCaps(dc,VERTSIZE)==h*9/5&&
        GetDeviceCaps(dc,PLANES)==4&&GetDeviceCaps(dc,BITSPIXEL)==1&&
        r.left==0&&r.top==0&&r.right==w&&r.bottom==h&&desk.right==w&&desk.bottom==h&&
        PtVisible(dc,w-1,h-1)&&!PtVisible(dc,w,h-1)&&!PtVisible(dc,w-1,h);
}
static int pan(HDC dc,int w,int h,int left,int top,int x,int y){
    int in[2],o[6];
    in[0]=left;in[1]=top;
    return Escape(dc,0x5860,sizeof(in),(LPSTR)in,(LPSTR)o)>0&&
        o[0]==x&&o[1]==y&&o[2]==160&&o[3]==100&&o[4]==w&&o[5]==h;
}
static int dot(HDC dc,int x,int y,COLORREF c){
    return SetPixel(dc,x,y,c)==c&&GetPixel(dc,x,y)==c;
}
int PASCAL WinMain(HINSTANCE app,HINSTANCE old,LPSTR cmd,int show){
    HMODULE video;
    Probe probe;
    HDC dc,fresh;
    DCLOOK slot;
    WORD staged;
    int w,h,fixed,state,x,y;
    COLORREF red=RGB(255,0,0),blue=RGB(0,0,255);
    if(old||GetWinFlags()&WF_PMODE)return 1;
    w=GetPrivateProfileInt("Test","Expected",0,"C:\\CGCHECK.INI");
    if(w!=160&&w!=320)return 2;
    fixed=w==160;h=fixed?100:200;x=w-160;y=h-100;
    logf=_lcreat("C:\\CGCHECK.LOG",0);
    if(logf==HFILE_ERROR)return 3;
    line("WIDTH",w);line("HEIGHT",h);
    video=GetModuleHandle("DISPLAY");
    probe=(Probe)GetProcAddress(video,"CgViewProbe");
    need("IDENTITY",probe&&probe(0)==0x4347);
    if(!probe||!good)goto done;
    need("PITCH_AND_BOUNDS",probe(1)==(WORD)w);
    need("UNKNOWN_REFUSED",probe(4)==0);
    dc=GetDC(0);
    if(!dc){good=0;goto done;}
    ShowCursor(FALSE);
    need("HELD_CLIP",screenDims(dc,w,h));
    need("GDI_LAYOUT",gdiCache(dc,w,h,0));
    need("GDI_WRONG_REFUSED",!gdiCache(dc,w,fixed?200:100,0));
    need("USER_LAYOUT",userCache(w,h,0));
    need("BASE_DC",look(dc,&slot)&&clean(&slot));
    evidence("BASE",&slot);
    state=SaveDC(dc);
    need("SAVED_REFUSED",state&&look(dc,&slot)&&!clean(&slot)&&slot.level==2&&slot.link);
    evidence("SAVED",&slot);
    IntersectClipRect(dc,158,98,161,101);
    need("HELD_CUSTOM_CLIP",PtVisible(dc,159,99)&&PtVisible(dc,160,100)!=fixed&&!PtVisible(dc,0,0));
    need("RESTORE_CLIP",state&&RestoreDC(dc,state)&&screenDims(dc,w,h));
    need("HOME",pan(dc,w,h,0,0,0,0));
    need("HOME_INK",dot(dc,0,0,red)&&dot(dc,1,0,blue)&&dot(dc,159,99,red));
    need("RAW_HOME",raw("C:\\CGHOME.BIN"));
    if(fixed){
        SetPixel(dc,160,100,blue);
        need("FIXED_OUTSIDE",GetPixel(dc,160,100)==0xffffffffUL);
    }else{
        need("FAR_INK",dot(dc,160,100,blue)&&dot(dc,161,100,red)&&dot(dc,319,199,blue));
    }
    need("ROUND_X",pan(dc,w,h,159,99,fixed?0:152,fixed?0:99));
    need("CLAMP_XY",pan(dc,w,h,321,201,x,y)&&pan(dc,w,h,-1,-1,x,y));
    need("GUARDED_LAYOUT",gdiCache(dc,w,h,0)&&userCache(w,h,0)&&look(dc,&slot)&&clean(&slot));
    need("BEFORE",raw("C:\\CGBEF.BIN"));
    need("ABORT_RESTORED",probe(3)==1&&probe(1)==(WORD)w&&pan(dc,w,h,-1,-1,x,y));
    need("ABORT",raw("C:\\CGABRT.BIN"));
    staged=probe(2);
    line("TRIAL_PAIR",staged);
    need("OPPOSITE_INK",staged==(fixed?0x00deU:0xc9deU));
    need("RETURNED",probe(1)==(WORD)w&&pan(dc,w,h,-1,-1,x,y));
    need("AFTER",raw("C:\\CGAFT.BIN"));
    fresh=GetDC(0);
    need("FRESH_CLIP",fresh&&screenDims(fresh,w,h));
    if(fresh)ReleaseDC(0,fresh);
    need("HELD_RETAINED",screenDims(dc,w,h)&&GetPixel(dc,159,99)==red&&GetPixel(dc,w-1,h-1)==(fixed?red:blue));
    need("HOME_AGAIN",pan(dc,w,h,0,0,0,0)&&probe(1)==(WORD)w);
    need("RESTORED",raw("C:\\CGREST.BIN"));
    ShowCursor(TRUE);
    ReleaseDC(0,dc);
done:
    line("PASS",good);_lclose(logf);ExitWindows(0,0);return 0;
}
