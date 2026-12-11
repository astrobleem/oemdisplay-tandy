/* A disposable, sole-task Windows 3.0 exercise, never a normal shell or
 * unrestricted USER/GDI change. Win16 stock signatures are a hard gate. */
typedef WORD (FAR PASCAL *Mode)(WORD,WORD,WORD,WORD);
typedef WORD (FAR PASCAL *Probe)(WORD);
typedef WORD (FAR PASCAL *TaskCount)(void);
typedef WORD (FAR PASCAL *Shape)(void FAR *);
typedef WORD (FAR PASCAL *Move)(WORD,WORD);
typedef int (FAR PASCAL *Visible)(HDC,HRGN);
typedef struct {WORD ax,ay,w,h,stride,color;BYTE masks[4];} CURSOR2;
static CURSOR2 arrow={0,0,2,2,1,0,{255,255,128,64}};
static HDC dc;
static HWND app,edit;
static Mode mode;
static Probe gate,back;
static TaskCount tasks;
static Shape shape;
static Move move;
static Visible selectVis;
static volatile BYTE FAR *vram=(volatile BYTE FAR *)0xb8000000L;
static HBITMAP palette;
static int baseWidth,clampedGap,ready,cold,movie;
static void mark(char *k,int w){
    HFILE f;char b[80];int len;
    if(!movie)return;
    f=_lopen("C:\\VIDMARK.LOG",OF_WRITE);
    if(f==HFILE_ERROR)f=_lcreat("C:\\VIDMARK.LOG",0);
    if(f==HFILE_ERROR){good=0;return;}
    _llseek(f,0,2);
    len=wsprintf(b,"%s=%d\r\n",(LPSTR)k,w);
    _lwrite(f,b,len);_lclose(f);
}
static void hold(DWORD ms){
    DWORD until;
    if(!movie)return;
    until=GetTickCount()+ms;
    while((long)(until-GetTickCount())>0)Yield();
}
static COLORREF colors[16]={
    0x000000L,0x800000L,0x008000L,0x808000L,0x000080L,0x800080L,0x008080L,0x808080L,
    0x404040L,0xff0000L,0x00ff00L,0xffff00L,0x0000ffL,0xff00ffL,0x00ffffL,0xffffffL};

long FAR PASCAL TestWnd(HWND w,UINT m,WPARAM a,LPARAM b){return DefWindowProc(w,m,a,b);}

static int owned(void){
    HWND w,next;
    int n=0;
    if(!tasks||tasks()!=1||GetModuleHandle("PROGMAN")||GetModuleHandle("TSHELL"))return 0;
    for(w=GetTopWindow(0);w;w=next){
        if(++n>64)return 0;
        if(w!=GetDesktopWindow()&&(IsWindowVisible(w)||IsZoomed(w)||IsIconic(w))){
            if(w!=app||GetWindowTask(w)!=GetCurrentTask()||IsZoomed(w)||IsIconic(w))return 0;
        }
        next=GetWindow(w,GW_HWNDNEXT);
        if(next==w)return 0;
    }
    return !app||(IsWindow(app)&&IsWindow(edit)&&GetWindowTask(edit)==GetCurrentTask());
}
static void unlock(LOCKMAP *m){
    if(m->us)GlobalUnlock(m->us);
    if(m->gd)GlobalUnlock(m->gd);
    memset(m,0,sizeof(*m));
}
static int widths(int w){
    RECT r;
    int state[6],in[2];
    in[0]=in[1]=-1;
    GetClientRect(GetDesktopWindow(),&r);
    if(!dims(&r,w,200))return 0;
    return GetSystemMetrics(SM_CXSCREEN)==w&&GetSystemMetrics(SM_CYSCREEN)==200&&
        GetSystemMetrics(SM_CYFULLSCREEN)==200-clampedGap&&
        GetDeviceCaps(dc,HORZSIZE)==(w==320?240:480)&&GetDeviceCaps(dc,VERTSIZE)==180&&
        GetClipBox(dc,&r)==SIMPLEREGION&&dims(&r,w,200)&&
        PtVisible(dc,w-1,199)&&!PtVisible(dc,w,199)&&!PtVisible(dc,w-1,200)&&
        Escape(dc,0x5860,sizeof(in),(LPSTR)in,(LPSTR)state)>0&&
        !state[0]&&!state[1]&&state[2]==w&&state[3]==200&&state[4]==w&&state[5]==200;
}
static int valid(int w){
    RECT r; HDC fresh; int ok;
    if(!widths(w)||!gdiCache(dc,w,200,0)||!userCache(w,200,0)||!cursorBounds(w,200)){
        GetClipBox(dc,&r);observeRect("BAD_CLIP",&r);
        observe("BAD_SCREEN_W",GetSystemMetrics(SM_CXSCREEN));
        observe("BAD_CAP_W",GetDeviceCaps(dc,HORZSIZE));
        return 0;
    }
    fresh=GetDC(0);
    if(!fresh)return 0;
    ok=gdiCache(fresh,w,200,0)&&GetClipBox(fresh,&r)==SIMPLEREGION&&dims(&r,w,200);
    ReleaseDC(0,fresh);return ok;
}
static int admit(LOCKMAP *m,int old,int newW){
    DCLOOK d;
    RECT box;
    memset(m,0,sizeof(*m));
    if(newW!=960-old||!owned()||!IsWindowVisible(app))return -1;
    GetWindowRect(app,&box);
    if(!fits(&box,newW,200))return -1;
    if(!cursorBounds(old,200)||!gdiLook(dc,&d)||d.level!=1||d.link||d.app||d.savedVis||
        !widths(old))return -2;
    if(gate(1)!=7||back(199)!=0x400||back(200)!=0x800||
        !gdiCache(dc,old,200,m)||!userCache(old,200,m)){unlock(m);return -3;}
    return 1;
}
static int commit(LOCKMAP *m,int w){
    WORD FAR *u=m->ud;
    WORD FAR *g=m->caps;
    if(!u||!g||!m->screen||mode(w,200,0,0)!=7)return 0;
    /* Leave the backing DDB device 4-plane at both widths; only the
     * physical scanout quantizes wide. Check stock cache before writing. */
    g[2]=(w==320?240:480);g[3]=180;
    g[4]=w;g[5]=200;
    u[0x009a/2]=w;u[0x009c/2]=200;
    u[0x00ba/2]=w;u[0x00bc/2]=200-clampedGap;
    u[0x0a10/2]=w;u[0x0a1a/2]=200;
    u[0x0826/2]=w+2*m->fx;u[0x0828/2]=200+2*m->fy;
    u[0x0832/2]=w+2*m->fx;u[0x0834/2]=200+2*m->fy;
    u[0x083e/2]=w;u[0x0840/2]=200;
    SetRectRgn(m->screen,0,0,w,200);
    if(!selectVis(dc,m->screen))return 0;
    SetWindowPos(GetDesktopWindow(),0,0,0,w,200,SWP_NOMOVE|SWP_NOACTIVATE|SWP_NOZORDER);
    ClipCursor(0);return cursorBounds(w,200);
}
static int raw(int w,int x,int y){
    unsigned a,b,o=(y&1)*0x2000U+(unsigned)(y/2)*80U;
    if(w==640){
        o+=x/8;
        a=7-(x&7);
        return ((vram[o]>>a)&1)|(((vram[o+0x4000U]>>a)&1)<<1);
    }
    o+=x/4;b=6-2*(x&3);
    return ((vram[o]>>b)&3)|(((vram[o+0x4000U]>>b)&3)<<2);
}
static int pixel(int w,int x,int y,int c,int physical){
    return SetPixel(dc,x,y,colors[c])==colors[c]&&GetPixel(dc,x,y)==colors[c]&&raw(w,x,y)==physical;
}
static int patterns(int w){
    static BYTE narrow[]={0,8,1,9,2,10,3,11,4,12,5,13,6,14,7,15};
    static BYTE wide[]={0,0,1,1,2,2,3,3,0,3,1,1,2,2,3,3};
    int i;RECT r;HBRUSH b;
    for(i=0;i<16;++i){
        SetRect(&r,16+i*18,142,34+i*18,161);
        b=CreateSolidBrush(colors[i]);
        if(!b)return 0;
        if(!FillRect(dc,&r,b)){DeleteObject(b);return 0;}
        DeleteObject(b);
        if(GetPixel(dc,20+i*18,151)!=colors[i]||raw(w,20+i*18,151)!=(w==640?wide[i]:narrow[i]))
            return 0;
    }
    return pixel(w,0,0,0,0)&&pixel(w,7,96,15,w==640?3:15)&&
        pixel(w,w-2,198,10,w==640?1:5)&&pixel(w,w-1,199,12,w==640?2:6);
}
static int cursor(int w){
    int before=raw(w,w-1,199);POINT p;
    SetCursorPos(w-1,199);GetCursorPos(&p);
    if(p.x!=w-1||p.y!=199)return 0;
    move(w-1,199);
    if(!shape((void FAR*)&arrow))return 0;
    p.x=raw(w,w-1,199);
    shape(0);
    return p.x==(before^(w==640?3:15))&&raw(w,w-1,199)==before;
}
static int ink(int init){
    int i,ok=1; HDC mem; HBITMAP old;
    if(init)palette=CreateCompatibleBitmap(dc,16,1);
    if(!palette)return 0;
    mem=CreateCompatibleDC(dc);
    if(!mem)return 0;
    old=SelectObject(mem,palette);
    if(!old)ok=0;
    for(i=0;i<16&&ok;++i){
        if(init&&SetPixel(mem,i,0,colors[i])!=colors[i])ok=0;
        if(GetPixel(mem,i,0)!=colors[i])ok=0;
    }
    if(old)SelectObject(mem,old);
    DeleteDC(mem);return ok;
}
static int document(void){
    char b[30];
    return GetWindowText(edit,b,sizeof(b))==18&&!lstrcmp(b,"Windows stays open");
}
/* The sole-shell witness owns this invalidation. Paint through the
 * real USER desktop/window procedures, not via a video fill or post edit. */
static int repaint(int w){
    HWND desktop=GetDesktopWindow();
    int x,y;
    InvalidateRect(desktop,0,TRUE);UpdateWindow(desktop);
    InvalidateRect(app,0,TRUE);UpdateWindow(app);
    InvalidateRect(edit,0,TRUE);UpdateWindow(edit);
    if(!document())return 0;
    if(w==320)return 1;
    for(y=108;y<112;++y)
        for(x=562;x<570;++x){
            COLORREF c=GetPixel(dc,x,y);
            if(c!=0&&c!=0xffffffffUL&&raw(w,x,y)!=0)return 1;
        }
    return 0;
}
static int capture(char *name){
    HFILE f=_lcreat(name,0);UINT n;
    if(f==HFILE_ERROR)return 0;
    n=_lwrite(f,(void FAR*)vram,32768U);_lclose(f);return n==32768U;
}
static int trial(int force){
    LOCKMAP m;
    int target=960-baseWidth,reached,backOK,decision;
    POINT position;
    if(admit(&m,baseWidth,target)!=1)return 0;
    GetCursorPos(&position);
    shape(0);
    if(!force)mark("REQUEST",target);
    reached=commit(&m,target)&&valid(target);
    need(force?"FORCED_TARGET":"MIXED_TARGET",reached);
    if(reached){
        need(force?"FORCED_TARGET_REPAINT":"TARGET_REPAINT",repaint(target));
        need(force?"FORCED_WITNESS":"TARGET_WITNESS",patterns(target)&&cursor(target)&&ink(0)&&document());
        if(!force){
            mark("SETTLED",target);hold(1800);
            need("TARGET_RAW",capture("C:\\CPWIDE.BIN"));
        }
    }
    /* Inject a wrong verification width after the real target stage,
     * taking the same restoration path. Never dispatch an extra task. */
    decision=reached&&widths(force?target+1:target);
    if(force)need("FORCED_POSTCHECK_REJECT",reached&&!decision);
    if(!force)mark("REQUEST",baseWidth);
    backOK=commit(&m,baseWidth)&&valid(baseWidth)&&ink(0)&&document();
    if(backOK)need(force?"FORCED_SOURCE_REPAINT":"SOURCE_REPAINT",repaint(baseWidth));
    SetCursorPos(position.x,position.y);
    unlock(&m);
    need(force?"ROLLBACK":"RETURN_SOURCE",backOK&&patterns(baseWidth)&&cursor(baseWidth));
    if(!force&&backOK){mark("SETTLED",baseWidth);hold(1500);mark("END",baseWidth);}
    return (force&&reached&&!decision&&backOK)?-5:decision&&backOK;
}
int PASCAL WinMain(HINSTANCE h,HINSTANCE prev,LPSTR cmd,int show){
    HMODULE d,u,g;FARPROC n,o;WNDCLASS c;RECT r;HRGN region;LOCKMAP m;int save;
    if(prev||GetWinFlags()&WF_PMODE)return 1;
    logf=_lcreat("C:\\CPGATE.LOG",0);
    if(logf==HFILE_ERROR)return 2;
    cold=GetPrivateProfileInt("Test","Cold",1,"C:\\CPGATE.INI");
    movie=!cold&&GetPrivateProfileInt("Test","Capture",0,"C:\\CPGATE.INI")==1;
    d=GetModuleHandle("DISPLAY");u=GetModuleHandle("USER");g=GetModuleHandle("GDI");
    gate=(Probe)GetProcAddress(d,"CpViewportGate");
    back=(Probe)GetProcAddress(d,"CpBackingRow");
    mode=(Mode)GetProcAddress(d,"CpCommitMode");
    shape=(Shape)GetProcAddress(d,MAKEINTRESOURCE(102));
    move=(Move)GetProcAddress(d,MAKEINTRESOURCE(103));
    tasks=(TaskCount)GetProcAddress(GetModuleHandle("KERNEL"),"GETNUMTASKS");
    n=GetProcAddress(g,"SELECTVISRGN");o=GetProcAddress(g,MAKEINTRESOURCE(105));
    selectVis=n&&n==o?(Visible)n:0;
    need("IDENTITY",gate&&back&&mode&&shape&&move&&selectVis&&tasks&&gate(0)==0x434d&&back(65535U)==0x4355);
    need("OWNED",owned());
    if(!good)goto done;
    dc=GetDC(0);
    if(!dc)goto done;
    baseWidth=GetSystemMetrics(SM_CXSCREEN);
    clampedGap=200-GetSystemMetrics(SM_CYFULLSCREEN);
    observe("WIDTH",baseWidth);observe("GAP",clampedGap);
    need("STOCK",clampedGap>0&&clampedGap<=24&&(baseWidth==320||baseWidth==640)&&valid(baseWidth));
    need("WRONG_MODE_REFUSED",mode(640,201,0,0)==0&&mode(640,200,8,0)==0&&valid(baseWidth));
    if(!good)goto done;
    memset(&c,0,sizeof(c));c.hInstance=h;c.lpfnWndProc=TestWnd;c.lpszClassName="CpModeApp";
    c.hbrBackground=GetStockObject(LTGRAY_BRUSH);
    if(!RegisterClass(&c))goto done;
    app=CreateWindow("CpModeApp","ColorPlus / Windows 3.0",WS_OVERLAPPEDWINDOW,18,24,189,66,0,0,h,0);
    if(!app)goto done;
    edit=CreateWindow("EDIT","Windows stays open",WS_CHILD|WS_VISIBLE|WS_BORDER|ES_AUTOHSCROLL,
        5,8,140,19,app,(HMENU)1,h,0);
    if(!edit)goto done;
    ShowWindow(app,SW_SHOW);UpdateWindow(app);
    need("EDIT",document()&&ink(1));
    shape(0);
    SetRect(&r,0,0,baseWidth,200);
    region=CreateRectRgnIndirect(&r);
    if(!region)goto done;
    SelectClipRgn(dc,region);
    need("EQUAL_APP_CLIP_REFUSED",admit(&m,baseWidth,960-baseWidth)==-2&&
        GetClipBox(dc,&r)==SIMPLEREGION&&dims(&r,baseWidth,200));
    SelectClipRgn(dc,0);DeleteObject(region);
    save=SaveDC(dc);
    if(!save)goto done;
    need("SAVED_DC_REFUSED",admit(&m,baseWidth,960-baseWidth)==-2);
    need("SAVED_DC_KEPT",RestoreDC(dc,save)&&valid(baseWidth));
    SetRect(&r,0,0,171,103);ClipCursor(&r);
    need("CUSTOM_CURSOR_REFUSED",cursorBounds(171,103)&&admit(&m,baseWidth,960-baseWidth)==-2&&cursorBounds(171,103));
    ClipCursor(0);
    need("BASE_WITNESS",patterns(baseWidth)&&cursor(baseWidth)&&document()&&ink(0));
    if(!good)goto done;
    need("BASE_RAW",capture("C:\\CPBEFORE.BIN"));
    if(!cold){
        mark("BEGIN",baseWidth);hold(1700);
        need("ROUNDTRIP",trial(0));
        need("FORCED_ROLLBACK",trial(1)==-5);
    }
    need("AFTER_RAW",capture("C:\\CPAFTER.BIN"));
    ready=1;
    line("FINISHED",1);
done:
    if(shape)shape(0);
    if(palette)DeleteObject(palette);
    if(app)DestroyWindow(app);
    if(dc)ReleaseDC(0,dc);
    line("PASS",good&&ready);_lclose(logf);ExitWindows(0,0);return 0;
}
