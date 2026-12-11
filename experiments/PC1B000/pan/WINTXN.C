/* Authorized only as the sole shell in a disposable stock Win3 guest.
 * No inventory/ownership inference from a general GDI or USER desktop. */
typedef WORD (FAR PASCAL *Geometry)(WORD,WORD,WORD,WORD);
typedef WORD (FAR PASCAL *Probe)(WORD);
typedef WORD (FAR PASCAL *View)(WORD,WORD);
typedef WORD (FAR PASCAL *TaskCount)(void);
typedef WORD (FAR PASCAL *Shape)(void FAR*);
typedef WORD (FAR PASCAL *Move)(WORD,WORD);
typedef int (FAR PASCAL *Visible)(HDC,HRGN);
static HDC held;
static Geometry geometry;
static Probe probe;
static View view;
static Shape shape;
static Move move;
static TaskCount tasks;
static Visible selectVis;
static ReadPlacement place;
static HWND inside,outside;
static int stockGap;
static POINT original;
typedef struct {WORD ax,ay,w,h,stride,color;BYTE masks[4];} CURSOR2;
static CURSOR2 arrow={0,0,2,2,1,0,{255,255,128,64}};
static volatile BYTE FAR *vram=(volatile BYTE FAR *)0xb0000000L;

long FAR PASCAL TestWnd(HWND w,UINT m,WPARAM a,LPARAM b){return DefWindowProc(w,m,a,b);}

static int owner(void){
    return tasks&&tasks()==1&&!GetModuleHandle("PROGMAN")&&!GetModuleHandle("TSHELL");
}
static int checkWindow(HWND w,int owned,int width,int height){
    RECT r;
    WORD show;
    if(w==GetDesktopWindow())return 1;
    if(!IsWindow(w))return 0;
    if(!owned&&!IsWindowVisible(w)&&!IsZoomed(w)&&!IsIconic(w))return 1;
    if(GetWindowTask(w)!=GetCurrentTask())return 0;
    if(IsZoomed(w)||IsIconic(w)){
        show=place(w,&r,0);
        if(show!=SW_SHOWMAXIMIZED&&show!=SW_SHOWMINIMIZED)return 0;
    }else GetWindowRect(w,&r);
    return fits(&r,width,height);
}
static int placement(int width,int height){
    HWND w,next;unsigned n=0;
    if(!inside||!checkWindow(inside,1,width,height))return 0;
    if(outside&&!checkWindow(outside,1,width,height))return 0;
    w=GetTopWindow(0);
    while(w){
        if(++n>64||!checkWindow(w,0,width,height))return 0;
        next=GetWindow(w,GW_HWNDNEXT);
        if(next==w)return 0;
        w=next;
    }
    return 1;
}
static void unlock(LOCKMAP *m){
    if(m->us)GlobalUnlock(m->us);
    if(m->gd)GlobalUnlock(m->gd);
    memset(m,0,sizeof(*m));
}
static int raw(int x,int y){
    WORD off=(y&1)*8192+(y/2)*80+x/2;int b=vram[off];
    return x&1?b&15:b>>4;
}
static int metric(int w,int h){
    RECT desk,r;
    GetClientRect(GetDesktopWindow(),&desk);
    return dims(&desk,w,h)&&GetClipBox(held,&r)==SIMPLEREGION&&dims(&r,w,h)&&
        PtVisible(held,w-1,h-1)&&!PtVisible(held,w,h-1)&&!PtVisible(held,w-1,h)&&
        GetDeviceCaps(held,HORZSIZE)==240&&GetDeviceCaps(held,VERTSIZE)==180&&
        GetSystemMetrics(SM_CXSCREEN)==w&&GetSystemMetrics(SM_CYSCREEN)==h&&
        GetSystemMetrics(SM_CYFULLSCREEN)==h-stockGap;
}
static int capture(char *name){
    HFILE f=_lcreat(name,0);UINT n;
    if(f==HFILE_ERROR)return 0;
    n=_lwrite(f,(void FAR*)0xb0000000L,16384U);
    _lclose(f);return n==16384U;
}
static int displayIs(int w,int h,int x,int y){
    return probe(0)==w&&probe(1)==h&&probe(2)==x&&probe(3)==y&&
        probe(4)==160&&probe(5)==38400&&probe(6)==0x5031&&
        *(volatile BYTE FAR*)0x00400049L==4;
}
static int admission(LOCKMAP *m,int w,int h,int newW,int newH){
    DCLOOK d;
    memset(m,0,sizeof(*m));
    if(!((w==320&&h==240&&newW==160&&newH==200)||(w==160&&h==200&&newW==320&&newH==240)))
        return -1;
    if(!owner()||!metric(w,h)||!cursorBounds(w,h)||!gdiLook(held,&d)||
       d.level!=1||d.link||d.app||d.savedVis)return -2;
    if(!placement(newW,newH))return -3;
    if(!displayIs(w,h,probe(2),probe(3))||
       !gdiCache(held,w,h,m)||!userCache(w,h,m)||m->gap!=stockGap){
        unlock(m);return -4;
    }
    return 1;
}
static int change(LOCKMAP *m,int w,int h,int left,int top){
    RECT verify;
    WORD FAR *u=m->ud;
    WORD FAR *g=m->caps;
    if(!u||!g||!m->screen||!selectVis)return 0;
    /* The sole-task fixture releases its own cursor overlay first. No
     * USER dispatch until both driver and descriptor shapes agree. */
    if(!geometry(w,h,left,top))return 0;
    g[4]=w;g[5]=h;
    g[26]=w;g[27]=(WORD)-h;g[30]=w;g[31]=(WORD)-h;
    u[0x009a/2]=w;u[0x009c/2]=h;
    u[0x00ba/2]=w;u[0x00bc/2]=h-m->gap;
    u[0x0a10/2]=w;u[0x0a1a/2]=h;
    u[0x0826/2]=w+2*m->fx;u[0x0828/2]=h+2*m->fy;
    u[0x0832/2]=w+2*m->fx;u[0x0834/2]=h+2*m->fy;
    u[0x083e/2]=w;u[0x0840/2]=h;
    SetRectRgn(m->screen,0,0,w,h);
    if(GetRgnBox(m->screen,&verify)!=SIMPLEREGION||!dims(&verify,w,h)||!selectVis(held,m->screen))return 0;
    SetWindowPos(GetDesktopWindow(),0,0,0,w,h,SWP_NOMOVE|SWP_NOACTIVATE|SWP_NOZORDER);
    /* USER's actual clamp is a separate relocated segment. Reapply the
     * public default only after the old default was proved in admission. */
    ClipCursor(0);
    return cursorBounds(w,h);
}
static int validate(int w,int h,int x,int y){
    HDC fresh;RECT r;int ok;
    if(!metric(w,h)||!gdiCache(held,w,h,0)||!userCache(w,h,0)||!displayIs(w,h,x,y)||!cursorBounds(w,h))
        return 0;
    fresh=GetDC(0);
    if(!fresh)return 0;
    ok=gdiCache(fresh,w,h,0)&&GetClipBox(fresh,&r)==SIMPLEREGION&&dims(&r,w,h);
    ReleaseDC(0,fresh);
    return ok;
}
static int cursorTrial(int px,int py){
    POINT actual;
    int before;
    SetCursorPos(px+151,py+191);
    GetCursorPos(&actual);
    if(actual.x!=px+151||actual.y!=py+191)return 0;
    SetCursorPos(px+159,py+199);
    GetCursorPos(&actual);
    if(actual.x!=px+159||actual.y!=py+199)return 0;
    move(px+159,py+199);
    before=raw(159,199);
    if(!shape((LPVOID)&arrow)||!probe(7)||raw(159,199)!=(before^15)){shape(0);return 0;}
    shape(0);
    return !probe(7)&&raw(159,199)==before;
}
static int trial(int force){
    LOCKMAP map;
    int sh,ink=0,cursor=0,base,homeCursor=0,accepted;
    COLORREF red=RGB(255,0,0),white=RGB(255,255,255),blue=RGB(0,0,255);
    if(admission(&map,320,240,160,200)!=1)return 0;
    shape(0);
    sh=change(&map,160,200,0,0)&&validate(160,200,0,0);
    if(sh&&GetPixel(held,159,199)==red&&GetPixel(held,160,200)==0xffffffffUL){
        ink=SetPixel(held,159,199,white)==white&&raw(159,199)==15;
        SetPixel(held,159,199,red);
        cursor=cursorTrial(0,0);
    }
    need(force?"FORCED_TARGET":"TARGET",sh&&ink);
    need(force?"FORCED_TARGET_CURSOR":"TARGET_CURSOR",cursor);
    /* The forced case presents an impossible target height to the same
     * post-check. It cannot pass or publish a general switching action.
     * All refusal paths leave through the verified restore transaction. */
    accepted=sh&&ink&&cursor&&validate(160,force?201:200,0,0);
    if(force)need("FORCED_POSTCHECK_REFUSED",sh&&ink&&cursor&&!accepted);
    else need("NORMAL_POSTCHECK",accepted);
    base=change(&map,320,240,160,40)&&validate(320,240,160,40);
    if(base){
        homeCursor=cursorTrial(160,40);
        SetCursorPos(original.x,original.y);
    }
    unlock(&map);
    need(force?"ROLLBACK_RESTORED":"RETURN_RESTORED",base&&GetPixel(held,159,199)==red&&
         GetPixel(held,160,40)==blue&&raw(0,0)==9);
    need(force?"ROLLBACK_CURSOR":"RETURN_CURSOR",homeCursor);
    if(!sh||!ink||!cursor||!base||!homeCursor)return 0;
    return force&&!accepted?-5:accepted&&!force;
}
int PASCAL WinMain(HINSTANCE h,HINSTANCE prev,LPSTR cmd,int show){
    HMODULE d,u,g,k;FARPROC n,o;WNDCLASS wc;LOCKMAP map;
    RECT r;HRGN app;int state;
    if(prev||GetWinFlags()&WF_PMODE)return 1;
    logf=_lcreat("C:\\CPLAY.LOG",0);
    if(logf==HFILE_ERROR)return 2;
    d=GetModuleHandle("DISPLAY");u=GetModuleHandle("USER");g=GetModuleHandle("GDI");k=GetModuleHandle("KERNEL");
    probe=(Probe)GetProcAddress(d,"LAYOUTPROBE");
    view=(View)GetProcAddress(d,"PC1VIEW");
    geometry=(Geometry)GetProcAddress(d,"PC1GEOMETRY");
    shape=(Shape)GetProcAddress(d,MAKEINTRESOURCE(102));
    move=(Move)GetProcAddress(d,MAKEINTRESOURCE(103));
    n=GetProcAddress(k,"GETNUMTASKS");o=GetProcAddress(k,MAKEINTRESOURCE(152));
    tasks=n&&n==o?(TaskCount)n:0;
    n=GetProcAddress(g,"SELECTVISRGN");o=GetProcAddress(g,MAKEINTRESOURCE(105));
    selectVis=n&&n==o?(Visible)n:0;
    n=GetProcAddress(u,"GETINTERNALWINDOWPOS");o=GetProcAddress(u,MAKEINTRESOURCE(460));
    place=n&&n==o?(ReadPlacement)n:0;
    need("OWNED_SHELL",owner());
    need("IDENTITY",probe&&view&&geometry&&shape&&move&&selectVis&&place&&displayIs(320,240,0,0));
    if(!good)goto done;
    held=GetDC(0);
    if(!held){good=0;goto done;}
    stockGap=240-GetSystemMetrics(SM_CYFULLSCREEN);
    need("SYSTEM_FONT",font(held,240)&&stockGap>0&&stockGap<=32);
    need("START_SIZE",validate(320,240,0,0));
    need("WRONG_PAIR",!geometry(160,240,0,0)&&validate(320,240,0,0));
    memset(&wc,0,sizeof(wc));wc.lpfnWndProc=TestWnd;wc.hInstance=h;wc.lpszClassName="P1OnlyTask";
    if(!good||!RegisterClass(&wc)){good=0;goto done;}
    inside=CreateWindow("P1OnlyTask","Inside",WS_OVERLAPPEDWINDOW,15,40,120,65,0,0,h,0);
    outside=CreateWindow("P1OnlyTask","Outside",WS_OVERLAPPEDWINDOW,20,160,102,75,0,0,h,0);
    if(!inside||!outside){good=0;goto done;}
    ShowWindow(inside,SW_SHOW);ShowWindow(outside,SW_SHOW);
    state=admission(&map,320,240,160,200);if(state==1)unlock(&map);
    need("OUTSIDE_REFUSED",state==-3);
    ShowWindow(outside,SW_SHOWMAXIMIZED);ShowWindow(outside,SW_HIDE);
    state=place(outside,&r,0);observeRect("HIDDEN",&r);
    need("HIDDEN_PLACEMENT",state==SW_SHOWMAXIMIZED&&!IsWindowVisible(outside)&&IsZoomed(outside)&&
         r.left==20&&r.top==160&&r.right==122&&r.bottom==235);
    state=admission(&map,320,240,160,200);if(state==1)unlock(&map);
    need("HIDDEN_REFUSED",state==-3);
    DestroyWindow(outside);outside=0;
    SetRect(&r,0,0,320,240);app=CreateRectRgnIndirect(&r);
    if(!app){good=0;goto done;}
    SelectClipRgn(held,app);
    need("APP_CLIP_REFUSED",admission(&map,320,240,160,200)==-2&&
         GetClipBox(held,&r)==SIMPLEREGION&&dims(&r,320,240));
    SelectClipRgn(held,0);DeleteObject(app);
    state=SaveDC(held);
    if(!state){good=0;goto done;}
    need("SAVED_DC_REFUSED",admission(&map,320,240,160,200)==-2);
    need("SAVED_DC_KEPT",RestoreDC(held,state)&&validate(320,240,0,0));
    SetRect(&r,0,0,70,75);ClipCursor(&r);
    need("CUSTOM_CURSOR_REFUSED",cursorBounds(70,75)&&admission(&map,320,240,160,200)==-2&&cursorBounds(70,75));
    ClipCursor(0);
    need("WATCH_PIXELS",cursorBounds(320,240)&&SetPixel(held,159,199,RGB(255,0,0))==RGB(255,0,0)&&
         SetPixel(held,160,40,RGB(0,0,255))==RGB(0,0,255));
    GetCursorPos(&original);shape(0);
    need("FAR",view(160,40)&&raw(0,0)==9&&displayIs(320,240,160,40));
    need("RAW_BEFORE",capture("C:\\RAW0.BIN"));
    if(!good)goto done;
    need("ROUNDTRIP",trial(0)==1);
    need("RAW_AFTER_ROUNDTRIP",capture("C:\\RAW1.BIN"));
    need("FORCED_ROLLBACK",trial(1)==-5);
    need("RAW_AFTER_ROLLBACK",capture("C:\\RAW2.BIN"));
    need("WINDOW_KEPT",IsWindow(inside)&&IsWindowVisible(inside));
done:
    if(shape)shape(0);
    if(inside)DestroyWindow(inside);
    if(outside)DestroyWindow(outside);
    if(held)ReleaseDC(0,held);
    line("PASS",good);_lclose(logf);ExitWindows(0,0);return 0;
}
