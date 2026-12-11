/* An owned disposable shell, not a persistent live switch UI.
 * No external application/window gets its state changed. Deliberately
 * reject caller-owned clipped/saved DCs rather than repair unknown stacks.
 */
typedef WORD (FAR PASCAL *Shape)(WORD,WORD,WORD,WORD);
typedef WORD (FAR PASCAL *Probe)(WORD);
typedef WORD (FAR PASCAL *TaskCount)(void);
typedef int (FAR PASCAL *Visible)(HDC,HRGN);
static HDC screenDC;
static Shape shape;
static Probe gate,back;
static TaskCount tasks;
static Visible selectVis;
static ReadPlacement place;
static int savedDepth,wantedW,wantedH;
static HWND ownedInside,ownedOutside;

long FAR PASCAL TestWnd(HWND w,UINT m,WPARAM a,LPARAM b){return DefWindowProc(w,m,a,b);}

static int checkWindow(HWND w,int owned){
    RECT r;
    WORD show;
    if(w==GetDesktopWindow())return 1;
    if(!IsWindow(w))return 0;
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
        GetDeviceCaps(screenDC,HORZSIZE)==(w==320?240:480)&&GetDeviceCaps(screenDC,VERTSIZE)==(h==200?180:360)&&
        GetSystemMetrics(SM_CXSCREEN)==w&&GetSystemMetrics(SM_CYSCREEN)==h;
}
static int pan(int move,int w,int h,int x,int y){
    int in[2],out[6];
    in[0]=move?x:-1;in[1]=move?y:-1;
    return Escape(screenDC,0x5860,sizeof(in),(LPSTR)in,(LPSTR)out)>0&&
        out[0]==x&&out[1]==y&&out[2]==320&&out[3]==200&&out[4]==w&&out[5]==h;
}
static int capture(char *name){
    HFILE f=_lcreat(name,0);UINT n;
    if(f==HFILE_ERROR)return 0;
    n=_lwrite(f,(void FAR*)0xb8000000L,32768U);
    _lclose(f);return n==32768U;
}
static int soleOwner(void){
    return tasks&&tasks()==1&&!GetModuleHandle("PROGMAN")&&!GetModuleHandle("TSHELL");
}
static int admission(LOCKMAP *m,int w,int h,int newW,int newH){
    memset(m,0,sizeof(*m));
    if(!soleOwner()||!((w==640&&h==400&&newW==320&&newH==200)||(w==320&&h==200&&newW==640&&newH==400)))
        return -1;
    if(savedDepth||!metric(w,h))return -2;
    if(!placement(newW,newH))return -3;
    if(gate(1)!=7||back(199)!=0x400||back(200)!=0x800||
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
    if(shape(w,h,left,top)!=7)return 0;
    g[2]=(w==320?240:480);g[3]=(h==200?180:360);
    g[4]=w;g[5]=h;
    u[0x009a/2]=w;u[0x009c/2]=h;
    u[0x00ba/2]=w;u[0x00bc/2]=h-16;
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
    if(admission(&map,640,400,320,200)!=1)return 0;
    small=change(&map,320,200,0,0)&&validate(320,200,0,0);
    if(small&&GetPixel(screenDC,319,199)==red&&GetPixel(screenDC,320,200)==0xffffffffUL){
        const volatile BYTE FAR *v=(const volatile BYTE FAR*)0xb8000000L;
        passed=SetPixel(screenDC,319,199,white)==white&&
            ((v[0x3f3f]&3)==3&&(v[0x7f3f]&3)==3);
        SetPixel(screenDC,319,199,red);
    }
    need(force?"FORCED_REACHED_FIXED":"REACHED_FIXED",small&&passed);
    /* Force a failure after publishing and successfully observing fixed.
     * In either path this investigation always returns to the full origin. */
    base=change(&map,640,400,320,200)&&validate(640,400,320,200);
    unlock(&map);
    need(force?"ROLLBACK_RESTORED":"EXIT_RESTORED",base&&GetPixel(screenDC,319,199)==red&&
       GetPixel(screenDC,320,200)==blue);
    if(force&&small&&passed&&base)return -5;
    return small&&passed&&base;
}
int PASCAL WinMain(HINSTANCE h,HINSTANCE prev,LPSTR cmd,int show){
    HMODULE driver,user,gdi;
    FARPROC n,o;
    WNDCLASS cls;
    HWND out,inside;
    RECT clip,box;
    HRGN appClip;
    LOCKMAP map;
    int state;
    if(prev||GetWinFlags()&WF_PMODE)return 1;
    logf=_lcreat("C:\\CPGATE.LOG",0);
    if(logf==HFILE_ERROR)return 2;
    tasks=(TaskCount)GetProcAddress(GetModuleHandle("KERNEL"),"GETNUMTASKS");
    need("OWNED_SHELL",soleOwner());
    driver=GetModuleHandle("DISPLAY");user=GetModuleHandle("USER");gdi=GetModuleHandle("GDI");
    gate=(Probe)GetProcAddress(driver,"CpViewportGate");
    back=(Probe)GetProcAddress(driver,"CpBackingRow");
    shape=(Shape)GetProcAddress(driver,"CpCommitShape");
    n=GetProcAddress(gdi,"SELECTVISRGN");o=GetProcAddress(gdi,MAKEINTRESOURCE(105));
    selectVis=n&&n==o?(Visible)n:0;
    n=GetProcAddress(user,"GETINTERNALWINDOWPOS");o=GetProcAddress(user,MAKEINTRESOURCE(460));
    place=n&&n==o?(ReadPlacement)n:0;
    need("IDENTITY",gate&&back&&shape&&selectVis&&place&&gate(0)==0x4351&&back(65535U)==0x4355);
    if(!good)goto done;
    screenDC=GetDC(0);
    if(!screenDC){good=0;goto done;}
    need("START_SIZE",validate(640,400,0,0));
    need("WRONG_PAIR",shape(320,400,0,0)==0&&validate(640,400,0,0));
    memset(&cls,0,sizeof(cls));cls.lpfnWndProc=TestWnd;cls.hInstance=h;cls.lpszClassName="CpTrialWnd";
    if(!RegisterClass(&cls)){good=0;goto release;}
    inside=CreateWindow("CpTrialWnd","Inside",WS_OVERLAPPEDWINDOW,35,40,120,65,0,0,h,0);
    out=CreateWindow("CpTrialWnd","Outside",WS_OVERLAPPEDWINDOW,130,160,140,75,0,0,h,0);
    if(!inside||!out){good=0;goto release;}
    ownedInside=inside;ownedOutside=out;
    ShowWindow(inside,SW_SHOW);ShowWindow(out,SW_SHOW);
    GetWindowRect(out,&box);
    observeRect("OUTSIDE_FIXTURE",&box);
    need("OUTSIDE_SETUP",box.left==130&&box.top==160&&box.right==270&&box.bottom==235);
    state=admission(&map,640,400,320,200);
    if(state==1)unlock(&map);
    need("OUTSIDE_NORMAL_REFUSED",state==-3);
    ShowWindow(out,SW_SHOWMAXIMIZED);ShowWindow(out,SW_HIDE);
    state=place(out,&box,0);
    observeRect("HIDDEN_FIXTURE",&box);
    need("HIDDEN_SETUP",state==SW_SHOWMAXIMIZED&&!IsWindowVisible(out)&&IsZoomed(out)&&
      box.left==130&&box.top==160&&box.right==270&&box.bottom==235);
    state=admission(&map,640,400,320,200);
    if(state==1)unlock(&map);
    need("HIDDEN_RESTORE_REFUSED",state==-3);
    DestroyWindow(out);
    ownedOutside=0;
    SetRect(&clip,13,17,316,195);
    appClip=CreateRectRgnIndirect(&clip);
    if(!appClip){good=0;goto release;}
    SelectClipRgn(screenDC,appClip);
    need("APP_CLIP_REFUSED",admission(&map,640,400,320,200)==-2&&
        GetClipBox(screenDC,&box)==SIMPLEREGION&&EqualRect(&clip,&box));
    SelectClipRgn(screenDC,0);DeleteObject(appClip);
    state=SaveDC(screenDC);
    if(!state){good=0;goto release;}
    savedDepth=1;
    need("OWN_SAVED_DC_REFUSED",admission(&map,640,400,320,200)==-2);
    savedDepth=0;
    need("OWN_SAVED_DC_KEPT",RestoreDC(screenDC,state)&&validate(640,400,0,0));
    need("WATCH_PIXELS",SetPixel(screenDC,319,199,RGB(255,0,0))==RGB(255,0,0)&&
        SetPixel(screenDC,320,200,RGB(0,0,255))==RGB(0,0,255));
    need("FAR",pan(1,640,400,320,200));
    need("RAW_BEFORE",capture("C:\\CPBEFORE.BIN"));
    need("ROUNDTRIP",trial(0)==1);
    need("FORCED_ROLLBACK",trial(1)==-5);
    need("RAW_AFTER",capture("C:\\CPAFTER.BIN"));
    need("WINDOW_KEPT",IsWindow(inside)&&IsWindowVisible(inside));
    DestroyWindow(inside);
release:
    ReleaseDC(0,screenDC);
done:
    line("PASS",good);_lclose(logf);ExitWindows(0,0);return 0;
}
