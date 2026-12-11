#include "CGLOCK.H"
/* An owned disposable shell, not a persistent live switch UI.
 * No external application/window gets its state changed. Deliberately
 * reject caller-owned clipped/saved DCs rather than repair unknown stacks.
 */
typedef WORD (FAR PASCAL *Shape)(WORD,WORD,WORD,WORD);
typedef WORD (FAR PASCAL *Probe)(WORD);
typedef int (FAR PASCAL *Visible)(HDC,HRGN);
static HDC screenDC;
static Shape shape;
static Probe gate;
static Visible selectVis;
static ReadPlacement place;
static int wantedW,wantedH;
static HWND ownedInside,ownedOutside;

#ifdef CG_KEY_TRIAL
static int keyObserving,keyDelayed;
#endif
long FAR PASCAL TestWnd(HWND w,UINT m,WPARAM a,LPARAM b){
#ifdef CG_KEY_TRIAL
    if(keyObserving&&w==ownedInside&&m>=WM_KEYFIRST&&m<=WM_KEYLAST){
        if(m==WM_SYSKEYDOWN&&a==VK_LEFT&&b==0x604b0001L)keyDelayed|=1;
        if(m==WM_SYSKEYDOWN&&a==VK_UP&&b==0x20480001L)keyDelayed|=2;
        return 0; /* Consume only this fixture's own keys; not a global hook. */
    }
#endif
    return DefWindowProc(w,m,a,b);
}

static int checkWindow(HWND w,int owned){
    RECT r;
    WORD show;
    if(w==GetDesktopWindow())return 1;
    if(!IsWindow(w))return 0;
    if(!owned&&w!=ownedInside&&w!=ownedOutside&&IsWindowVisible(w))return 0;
    if(!owned&&!IsWindowVisible(w)&&!IsZoomed(w)&&!IsIconic(w))return 1;
    if(GetWindowTask(w)!=GetCurrentTask())return 0;
    if(IsZoomed(w)||IsIconic(w)){
        if(!place)return 0;
        show=place(w,&r,0);
        if(show!=SW_SHOWMAXIMIZED&&show!=SW_SHOWMINIMIZED)return 0;
    }else GetWindowRect(w,&r);
    return fits(&r,wantedW,wantedH);
}
static int placement(int x,int y){
    HWND current,after;
    unsigned count=0;
    wantedW=x;wantedH=y;
    /* The lab shell knows its own two exact window handles. Check them
     * directly (including a hidden saved window) before the global scan. */
    if(!ownedInside||!checkWindow(ownedInside,1))return 0;
    if(ownedOutside&&!checkWindow(ownedOutside,1))return 0;
    current=GetTopWindow(0);
    while(current){
        if(++count>64||!checkWindow(current,0))return 0;
        after=GetWindow(current,GW_HWNDNEXT);
        if(after==current)return 0;
        current=after;
    }
    return 1;
}
static void unlock(LOCKMAP *m){
    if(m->us)GlobalUnlock(m->us);
    if(m->gd)GlobalUnlock(m->gd);
    memset(m,0,sizeof(*m));
}
static int metric(int w,int h){
    RECT desk,r;
    GetClientRect(GetDesktopWindow(),&desk);
    return dims(&desk,w,h)&&GetClipBox(screenDC,&r)==SIMPLEREGION&&dims(&r,w,h)&&
        PtVisible(screenDC,w-1,h-1)&&!PtVisible(screenDC,w,h-1)&&!PtVisible(screenDC,w-1,h)&&
        GetDeviceCaps(screenDC,HORZSIZE)==(w==160?240:480)&&GetDeviceCaps(screenDC,VERTSIZE)==(h==100?180:360)&&
        GetSystemMetrics(SM_CXSCREEN)==w&&GetSystemMetrics(SM_CYSCREEN)==h;
}
static int pan(int move,int w,int h,int x,int y){
    int in[2],out[6];
    in[0]=move?x:-1;in[1]=move?y:-1;
    return Escape(screenDC,0x5860,sizeof(in),(LPSTR)in,(LPSTR)out)>0&&
        out[0]==x&&out[1]==y&&out[2]==160&&out[3]==100&&out[4]==w&&out[5]==h;
}
static int capture(char *name){
    HFILE f=_lcreat(name,0);UINT n;
    if(f==HFILE_ERROR)return 0;
    n=_lwrite(f,(void FAR*)0xb8000000L,16000U);
    _lclose(f);return n==16000U;
}
static int admission(LOCKMAP *m,int w,int h,int newW,int newH){
    DCLOOK slot;
    memset(m,0,sizeof(*m));
    if(!((w==320&&h==200&&newW==160&&newH==100)||(w==160&&h==100&&newW==320&&newH==200)))
        return -1;
    if(!metric(w,h)||!look(screenDC,&slot)||!clean(&slot))return -2;
    if(!placement(newW,newH))return -3;
    if(gate(1)!=(WORD)w||
        !gdiCache(screenDC,w,h,m)||!userCache(w,h,m)){
        unlock(m);return -4;
    }
    return 1;
}
static int change(LOCKMAP *m,int w,int h,int left,int top){
    RECT verify;
    WORD FAR *u=m->ud;
    WORD FAR *g=m->caps;
    if(!u||!g||!m->screen||!selectVis)return 0;
    /* No app or USER dispatch before both driver and descriptor tuples
     * are changed. Never Disable/Enable; that clears the full backing. */
    if(m->gap!=8||shape(w,h,left,top)!=1)return 0;
    g[2]=(w==160?240:480);g[3]=(h==100?180:360);
    g[4]=w;g[5]=h;
    u[0x009a/2]=w;u[0x009c/2]=h;
    u[0x00ba/2]=w;u[0x00bc/2]=h-m->gap;
    u[0x0a10/2]=w;u[0x0a1a/2]=h;
    u[0x0826/2]=w+2*m->fx;u[0x0828/2]=h+2*m->fy;
    u[0x0832/2]=w+2*m->fx;u[0x0834/2]=h+2*m->fy;
    u[0x083e/2]=w;u[0x0840/2]=h;
    SetRectRgn(m->screen,0,0,w,h);
    if(GetRgnBox(m->screen,&verify)!=SIMPLEREGION||!dims(&verify,w,h)||!selectVis(screenDC,m->screen))return 0;
    SetWindowPos(GetDesktopWindow(),0,0,0,w,h,SWP_NOMOVE|SWP_NOACTIVATE|SWP_NOZORDER);
    return 1;
}
static int validate(int w,int h,int x,int y){
    HDC fresh;
    RECT r;
    int ok;
    if(!metric(w,h)){
        GetClipBox(screenDC,&r);observeRect("BAD_HELD",&r);
        GetClientRect(GetDesktopWindow(),&r);observeRect("BAD_DESKTOP",&r);
        observe("BAD_GDI_INCH_W",GetDeviceCaps(screenDC,HORZSIZE));
        observe("BAD_GDI_INCH_H",GetDeviceCaps(screenDC,VERTSIZE));
        observe("BAD_USER_W",GetSystemMetrics(SM_CXSCREEN));observe("BAD_USER_H",GetSystemMetrics(SM_CYSCREEN));
        return 0;
    }
    ok=gdiCache(screenDC,w,h,0)&&userCache(w,h,0)&&pan(0,w,h,x,y);
    if(!ok){observe("INTERNAL_LAYOUT_DISAGREES",1);return 0;}
    fresh=GetDC(0);
    if(!fresh)return 0;
    ok=gdiCache(fresh,w,h,0)&&GetClipBox(fresh,&r)==SIMPLEREGION&&dims(&r,w,h);
    ReleaseDC(0,fresh);
    return ok;
}
static int trial(int force){
    LOCKMAP map;
    int small,base,passed=0;
    COLORREF red=RGB(255,0,0),white=RGB(255,255,255),blue=RGB(0,0,255);
    if(admission(&map,320,200,160,100)!=1)return 0;
    small=change(&map,160,100,0,0)&&validate(160,100,0,0);
    if(small&&GetPixel(screenDC,159,99)==red&&GetPixel(screenDC,160,100)==0xffffffffUL){
        const volatile BYTE FAR *v=(const volatile BYTE FAR*)0xb8000000L;
        passed=SetPixel(screenDC,159,99,white)==white&&
            (v[15998]==0xde&&(v[15999]&15)==15);
        SetPixel(screenDC,159,99,red);
    }
    need(force?"FORCED_REACHED_FIXED":"REACHED_FIXED",small&&passed);
    /* Inject an invalid off-grid origin into the restore request and
     * require the live fixed desktop to remain coherent on refusal. */
    if(force){
        passed=passed&&shape(320,200,77,3)==0&&validate(160,100,0,0);
        need("OFF_GRID_REFUSED",passed);
    }
    base=change(&map,320,200,160,100)&&validate(320,200,160,100);
    unlock(&map);
    need(force?"ROLLBACK_RESTORED":"EXIT_RESTORED",base&&GetPixel(screenDC,159,99)==red&&
       GetPixel(screenDC,160,100)==blue);
    if(force&&small&&passed&&base)return -5;
    return small&&passed&&base;
}
#ifdef CG_OWNER_TRIAL
#include "CGOWNWIN.H"
#endif
int PASCAL WinMain(HINSTANCE h,HINSTANCE prev,LPSTR cmd,int show){
    HMODULE driver,user,gdi;
    FARPROC n,o;
    WNDCLASS cls;
    HWND out,inside;
    RECT clip,box;
    HRGN appClip;
    LOCKMAP map;
    int state;
    VisAction saveVis,restoreVis;
    DCLOOK slot;
    if(prev||GetWinFlags()&WF_PMODE)return 1;
    /* Never execute a transaction if the fixture is accidentally launched
     * on an installed desktop, even when this driver happens to be loaded. */
    if(GetPrivateProfileInt("Test","Owned",0,"C:\\CGCHECK.INI")!=1||
       GetModuleHandle("PROGMAN")||GetModuleHandle("TSHELL"))return 1;
    logf=_lcreat("C:\\CGCHECK.LOG",0);
    if(logf==HFILE_ERROR)return 2;
    need("OWNED_SHELL",!GetModuleHandle("PROGMAN")&&!GetModuleHandle("TSHELL"));
    driver=GetModuleHandle("DISPLAY");user=GetModuleHandle("USER");gdi=GetModuleHandle("GDI");
    gate=(Probe)GetProcAddress(driver,"CgViewProbe");
    shape=(Shape)GetProcAddress(driver,"CgFixtureShape");
    n=GetProcAddress(gdi,"SELECTVISRGN");o=GetProcAddress(gdi,MAKEINTRESOURCE(105));
    selectVis=n&&n==o?(Visible)n:0;
    n=GetProcAddress(user,"GETINTERNALWINDOWPOS");o=GetProcAddress(user,MAKEINTRESOURCE(460));
    place=n&&n==o?(ReadPlacement)n:0;
    need("IDENTITY",gate&&shape&&selectVis&&place&&gate(0)==0x4347);
    saveVis=(VisAction)GetProcAddress(gdi,"SAVEVISRGN");
    restoreVis=(VisAction)GetProcAddress(gdi,"RESTOREVISRGN");
    need("VISIBLE_API",saveVis&&restoreVis&&(FARPROC)saveVis==GetProcAddress(gdi,MAKEINTRESOURCE(129))&&
       (FARPROC)restoreVis==GetProcAddress(gdi,MAKEINTRESOURCE(130)));
    if(!good)goto done;
    screenDC=GetDC(0);
    if(!screenDC){good=0;goto done;}
    memset(&slot,0,sizeof(slot));
    ShowCursor(FALSE);
    need("START_SIZE",validate(320,200,0,0)&&look(screenDC,&slot)&&clean(&slot));
    evidence("START",&slot);
    if(!good)goto release;
    need("WRONG_PAIR",shape(160,200,0,0)==0&&validate(320,200,0,0));
    if(!good)goto release;
    memset(&cls,0,sizeof(cls));cls.lpfnWndProc=TestWnd;cls.hInstance=h;cls.lpszClassName="CgTrialWnd";
    if(!RegisterClass(&cls)){good=0;goto release;}
    inside=CreateWindow("CgTrialWnd","Inside",WS_OVERLAPPEDWINDOW,8,12,120,65,0,0,h,0);
    out=CreateWindow("CgTrialWnd","Outside",WS_OVERLAPPEDWINDOW,10,64,140,75,0,0,h,0);
    if(!inside||!out){good=0;goto release;}
    ownedInside=inside;ownedOutside=out;
    ShowWindow(inside,SW_SHOW);ShowWindow(out,SW_SHOW);
    GetWindowRect(out,&box);
    observeRect("OUTSIDE_FIXTURE",&box);
    need("OUTSIDE_SETUP",box.left==10&&box.top==64&&box.right==150&&box.bottom==139);
    state=admission(&map,320,200,160,100);
    if(state==1)unlock(&map);
    need("OUTSIDE_NORMAL_REFUSED",state==-3);
    ShowWindow(out,SW_SHOWMAXIMIZED);ShowWindow(out,SW_HIDE);
    state=place(out,&box,0);
    observeRect("HIDDEN_FIXTURE",&box);
    need("HIDDEN_SETUP",state==SW_SHOWMAXIMIZED&&!IsWindowVisible(out)&&IsZoomed(out)&&
      box.left==10&&box.top==64&&box.right==150&&box.bottom==139);
    state=admission(&map,320,200,160,100);
    if(state==1)unlock(&map);
    need("HIDDEN_RESTORE_REFUSED",state==-3);
    DestroyWindow(out);
    ownedOutside=0;
    /* A full-screen rectangle can mask an app clip or a saved region.
     * Read only the fixture's own current DC, never a stale numeric ID. */
    SetRect(&clip,0,0,320,200);
    appClip=CreateRectRgnIndirect(&clip);
    if(!appClip){good=0;goto release;}
    SelectClipRgn(screenDC,appClip);
    need("APP_CLIP_REFUSED",admission(&map,320,200,160,100)==-2&&
        GetClipBox(screenDC,&box)==SIMPLEREGION&&EqualRect(&clip,&box));
    SelectClipRgn(screenDC,0);DeleteObject(appClip);
    state=SaveDC(screenDC);
    if(!state){good=0;goto release;}
    need("OWN_SAVED_DC_REFUSED",admission(&map,320,200,160,100)==-2);
    need("OWN_SAVED_DC_KEPT",RestoreDC(screenDC,state)&&validate(320,200,0,0));
    saveVis(screenDC);
    need("OWN_SAVED_VIS_REFUSED",admission(&map,320,200,160,100)==-2);
    restoreVis(screenDC);
    need("OWN_SAVED_VIS_KEPT",look(screenDC,&slot)&&clean(&slot)&&validate(320,200,0,0));
    if(!good)goto release;
    need("WATCH_PIXELS",SetPixel(screenDC,159,99,RGB(255,0,0))==RGB(255,0,0)&&
        SetPixel(screenDC,160,100,RGB(0,0,255))==RGB(0,0,255));
    need("FAR",pan(1,320,200,160,100)&&GetPixel(screenDC,160,100)==RGB(0,0,255));
    if(!good)goto release;
    need("RAW_BEFORE",capture("C:\\CGBEF.BIN"));
    need("ROUNDTRIP",trial(0)==1);
    need("FORCED_ROLLBACK",trial(1)==-5);
#ifdef CG_OWNER_TRIAL
    if(good)ownedController(h);
#endif
    need("RAW_AFTER",capture("C:\\CGAFT.BIN"));
    need("WINDOW_KEPT",IsWindow(inside)&&IsWindowVisible(inside));
    DestroyWindow(inside);
release:
    ShowCursor(TRUE);
    ReleaseDC(0,screenDC);
done:
    line("PASS",good);_lclose(logf);ExitWindows(0,0);return 0;
}
