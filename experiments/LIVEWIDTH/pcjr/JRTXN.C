/* An owned disposable shell, not a persistent live switch UI.
 * No external application/window gets its state changed. Deliberately
 * reject caller-owned clipped/saved DCs rather than repair unknown stacks.
 */
typedef WORD (FAR PASCAL *Shape)(WORD,WORD,WORD,WORD);
typedef WORD (FAR PASCAL *Probe)(WORD);
typedef int (FAR PASCAL *Visible)(HDC,HRGN);
static HDC screenDC;
static Shape shape;
static Probe back;
static WORD (FAR PASCAL *ready)(void);
static Visible selectVis;
static ReadPlacement place;
static int wantedW,wantedH;
static HWND ownedInside,ownedOutside,keptEdit;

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
    n=_lwrite(f,(void FAR*)0x18000000L,32768U);
    _lclose(f);return n==32768U;
}
static int admission(LOCKMAP *m,int w,int h,int newW,int newH){
    DCLOOK dc;
    memset(m,0,sizeof(*m));
    if(!((w==640&&h==400&&newW==320&&newH==200)||(w==320&&h==200&&newW==640&&newH==400)))
        return -1;
    if(!metric(w,h)||!look(screenDC,&dc)||!clean(&dc))return -2;
    if(!placement(newW,newH))return -3;
    if(ready()!=0x1800||back(199)!=0x400||back(200)!=0x800||
        !gdiCache(screenDC,w,h,m)||!userCache(w,h,m)){
        unlock(m);return -4;
    }
    /* Recheck after both movable Windows blocks have actually locked. */
    if(!placement(newW,newH)||!look(screenDC,&dc)||!clean(&dc)){
        unlock(m);return -2;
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
    if(shape(w,h,left,top)!=1)return 0;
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
    DCLOOK dc;
    if(!metric(w,h)||!look(screenDC,&dc)||!clean(&dc)){
        GetClipBox(screenDC,&r);observeRect("BAD_HELD",&r);
        GetClientRect(GetDesktopWindow(),&r);observeRect("BAD_DESKTOP",&r);
        observe("BAD_GDI_INCH_W",GetDeviceCaps(screenDC,HORZSIZE));
        observe("BAD_GDI_INCH_H",GetDeviceCaps(screenDC,VERTSIZE));
        observe("BAD_USER_W",GetSystemMetrics(SM_CXSCREEN));observe("BAD_USER_H",GetSystemMetrics(SM_CYSCREEN));
        return 0;
    }
    ok=gdiCache(screenDC,w,h,0)&&userCache(w,h,0)&&pan(0,w,h,x,y)&&
       ready()==0x1800&&back(199)==0x400&&back(200)==0x800;
    if(!ok){observe("INTERNAL_LAYOUT_DISAGREES",1);return 0;}
    fresh=GetDC(0);
    if(!fresh)return 0;
    ok=gdiCache(fresh,w,h,0)&&GetClipBox(fresh,&r)==SIMPLEREGION&&dims(&r,w,h);
    ReleaseDC(0,fresh);
    return ok;
}
static int editStillThere(void){
    char text[24];
    return keptEdit&&IsWindow(keptEdit)&&GetWindowText(keptEdit,text,sizeof(text))==15&&
        !lstrcmp(text,"same PCjr edit!");
}
static int trial(int force){
    LOCKMAP map;
    int small,base,passed=0;
    COLORREF red=RGB(255,0,0),white=RGB(255,255,255),blue=RGB(0,0,255);
    if(admission(&map,640,400,320,200)!=1)return 0;
    small=change(&map,320,200,0,0)&&validate(320,200,0,0);
    if(small&&editStillThere()&&GetPixel(screenDC,319,199)==red&&GetPixel(screenDC,320,200)==0xffffffffUL){
        const volatile BYTE FAR *v=(const volatile BYTE FAR*)0x18000000L;
        passed=SetPixel(screenDC,319,199,white)==white&&
            (v[0x7f3f]&15)==15;
        SetPixel(screenDC,319,199,red);
    }
    need(force?"FORCED_REACHED_FIXED":"REACHED_FIXED",small&&passed);
    /* Force a failure after publishing and successfully observing fixed.
     * In either path this investigation always returns to the full origin. */
    base=change(&map,640,400,320,200)&&validate(640,400,320,200);
    unlock(&map);
    need(force?"ROLLBACK_RESTORED":"EXIT_RESTORED",base&&editStillThere()&&GetPixel(screenDC,319,199)==red&&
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
    HRGN appClip=0,raw=0,hole=0;
    LOCKMAP map,rawRestore;
    int state,second,result;
    DCLOOK hold;
    if(prev||GetWinFlags()&WF_PMODE)return 1;
    logf=_lcreat("C:\\JRLAY.LOG",0);
    if(logf==HFILE_ERROR)return 2;
    need("OWNED_SHELL",!GetModuleHandle("PROGMAN")&&!GetModuleHandle("TSHELL"));
    driver=GetModuleHandle("DISPLAY");user=GetModuleHandle("USER");gdi=GetModuleHandle("GDI");
    ready=(WORD (FAR PASCAL *)(void))GetProcAddress(driver,MAKEINTRESOURCE(514));
    back=(Probe)GetProcAddress(driver,MAKEINTRESOURCE(516));
    shape=(Shape)GetProcAddress(driver,MAKEINTRESOURCE(518));
    n=GetProcAddress(gdi,"SELECTVISRGN");o=GetProcAddress(gdi,MAKEINTRESOURCE(105));
    selectVis=n&&n==o?(Visible)n:0;
    n=GetProcAddress(user,"GETINTERNALWINDOWPOS");o=GetProcAddress(user,MAKEINTRESOURCE(460));
    place=n&&n==o?(ReadPlacement)n:0;
    need("IDENTITY",ready&&back&&shape&&selectVis&&place&&ready()==0x1800&&back(65535U)==0x4a42);
    if(!good)goto done;
    screenDC=GetDC(0);
    if(!screenDC){good=0;goto done;}
    need("ACTUAL_PCJR_PAGE",*(const WORD FAR*)0x00400013UL==640&&
        *(const BYTE FAR*)0x00400049UL==9&&
        (*(const BYTE FAR*)0x0040008aUL&0x3f)==0x36);
    need("START_SIZE",validate(640,400,0,0));
    if(!good)goto release;
    need("WRONG_PAIR",shape(320,400,0,0)==0&&validate(640,400,0,0));
    memset(&cls,0,sizeof(cls));cls.lpfnWndProc=TestWnd;cls.hInstance=h;cls.lpszClassName="JrTrialWnd";
    if(!RegisterClass(&cls)){good=0;goto release;}
    inside=CreateWindow("JrTrialWnd","Inside",WS_OVERLAPPEDWINDOW,35,40,120,65,0,0,h,0);
    out=CreateWindow("JrTrialWnd","Outside",WS_OVERLAPPEDWINDOW,130,160,140,75,0,0,h,0);
    if(!inside||!out){good=0;goto release;}
    ownedInside=inside;ownedOutside=out;
    keptEdit=CreateWindow("Edit","same PCjr edit!",WS_CHILD|WS_VISIBLE|WS_BORDER,
                          5,7,95,16,inside,(HMENU)1,h,0);
    need("EDIT_CREATED",editStillThere());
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
    /* These contexts have the SAME bounds: public bounding boxes alone
     * do not prove that the caller has no custom clip or saved DC stack. */
    SetRect(&clip,0,0,640,400);
    appClip=CreateRectRgnIndirect(&clip);
    if(!appClip){good=0;goto release;}
    SelectClipRgn(screenDC,appClip);
    need("APP_CLIP_REFUSED",admission(&map,640,400,320,200)==-2&&
        metric(640,400)&&look(screenDC,&hold)&&hold.app&&!clean(&hold));
    SelectClipRgn(screenDC,0);DeleteObject(appClip);appClip=0;
    state=SaveDC(screenDC);
    second=state?SaveDC(screenDC):0;
    if(!state||!second){if(state)RestoreDC(screenDC,state);good=0;goto release;}
    need("OWN_SAVED_DC_REFUSED",admission(&map,640,400,320,200)==-2&&metric(640,400)&&
        look(screenDC,&hold)&&hold.level==3&&hold.link&&!clean(&hold));
    need("OWN_SAVED_DC_KEPT",RestoreDC(screenDC,state)&&validate(640,400,0,0));
    memset(&rawRestore,0,sizeof(rawRestore));
    raw=CreateRectRgn(0,0,640,400);hole=CreateRectRgn(13,17,32,34);
    if(!raw||!hole||CombineRgn(raw,raw,hole,RGN_DIFF)!=COMPLEXREGION||
        !userCache(640,400,&rawRestore)){
        good=0;goto release;
    }
    need("RAW_CLIP_REFUSED",selectVis(screenDC,raw)&&!PtVisible(screenDC,16,20)&&
        admission(&map,640,400,320,200)==-2&&
        !PtVisible(screenDC,16,20));
    need("RAW_CLIP_KEPT",selectVis(screenDC,rawRestore.screen)&&PtVisible(screenDC,16,20)&&metric(640,400));
    unlock(&rawRestore);DeleteObject(raw);DeleteObject(hole);raw=hole=0;
    need("WATCH_PIXELS",SetPixel(screenDC,319,199,RGB(255,0,0))==RGB(255,0,0)&&
        SetPixel(screenDC,320,200,RGB(0,0,255))==RGB(0,0,255));
    need("FAR",pan(1,640,400,320,200));
    need("RAW_BEFORE",capture("C:\\JRBEFORE.BIN"));
    result=trial(0);
    need("ROUNDTRIP",result==1);
    if(result!=1)goto release;
    need("RAW_AFTER_NORMAL",capture("C:\\JRMID.BIN"));
    need("FORCED_ROLLBACK",trial(1)==-5);
    need("RAW_AFTER",capture("C:\\JRAFTER.BIN"));
    need("WINDOW_KEPT",IsWindow(inside)&&IsWindowVisible(inside)&&editStillThere());
    DestroyWindow(inside);
release:
    if(appClip)DeleteObject(appClip);
    if(raw)DeleteObject(raw);
    if(hole)DeleteObject(hole);
    ReleaseDC(0,screenDC);
done:
    line("PASS",good);_lclose(logf);ExitWindows(0,0);return 0;
}
