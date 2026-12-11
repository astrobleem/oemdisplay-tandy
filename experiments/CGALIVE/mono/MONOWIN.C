#include "CGLOCK.H"
#include "CLAMP.H"
typedef WORD (FAR PASCAL *Command)(WORD);
typedef WORD (FAR PASCAL *TaskCount)(void);
typedef WORD (FAR PASCAL *Shape)(void FAR*);
typedef WORD (FAR PASCAL *Move)(WORD,WORD);
typedef int (FAR PASCAL *Visible)(HDC,HRGN);
static HDC held;
static HWND inside;
static Command width;
static TaskCount count;
static Shape shape;
static Move move;
static Visible setVis;
static ReadPlacement place;
static int gap;
typedef struct {WORD hotx,hoty,w,h,stride,color;BYTE masks[4];} CSHAPE;
static CSHAPE cur={0,0,2,2,1,0,{255,255,128,64}};
static volatile BYTE FAR *vram=(volatile BYTE FAR*)0xb8000000L;

long FAR PASCAL TestWnd(HWND w,UINT m,WPARAM a,LPARAM b){return DefWindowProc(w,m,a,b);}
static FARPROC tied(HMODULE m,LPSTR name,WORD ordinal){
    FARPROC p=GetProcAddress(m,name);
    return p&&p==GetProcAddress(m,MAKEINTRESOURCE(ordinal))?p:0;
}
static void unlock(LOCKMAP *m){
    if(m->gd)GlobalUnlock(m->gd);
    if(m->us)GlobalUnlock(m->us);
    memset(m,0,sizeof(*m));
}
static int windowFits(HWND w,int extent){
    RECT r;
    WORD mode;
    if(w==GetDesktopWindow())return 1;
    if(!IsWindow(w))return 0;
    if(w!=inside&&!IsWindowVisible(w)&&!IsIconic(w)&&!IsZoomed(w))return 1;
    if(GetWindowTask(w)!=GetCurrentTask())return 0;
    if(IsZoomed(w)||IsIconic(w)){
        mode=place(w,&r,0);
        if(mode!=SW_SHOWMAXIMIZED&&mode!=SW_SHOWMINIMIZED)return 0;
    }else GetWindowRect(w,&r);
    return fits(&r,extent,200);
}
static int allFit(int extent){
    HWND w=GetTopWindow(0),next;
    unsigned n=0;
    if(!inside||!windowFits(inside,extent))return 0;
    while(w){
        if(++n>64||!windowFits(w,extent))return 0;
        next=GetWindow(w,GW_HWNDNEXT);
        if(next==w)return 0;
        w=next;
    }
    return 1;
}
static int metric(int w){
    RECT d,r;
    GetClientRect(GetDesktopWindow(),&d);
    return dims(&d,w,200)&&GetClipBox(held,&r)==SIMPLEREGION&&dims(&r,w,200)&&
        PtVisible(held,w-1,199)&&!PtVisible(held,w,199)&&
        GetDeviceCaps(held,HORZSIZE)==240&&GetDeviceCaps(held,VERTSIZE)==180&&
        GetDeviceCaps(held,NUMCOLORS)==2&&GetSystemMetrics(SM_CXSCREEN)==w&&
        GetSystemMetrics(SM_CYSCREEN)==200&&GetSystemMetrics(SM_CYFULLSCREEN)==200-gap&&
        width(1)==w&&cursorBounds(w,200);
}
static int admit(LOCKMAP *m,int w,int target){
    DCLOOK d;
    memset(m,0,sizeof(*m));
    if(!((w==640&&target==320)||(w==320&&target==640)))return 0;
    if(count()!=1||GetModuleHandle("PROGMAN")||GetModuleHandle("TSHELL")||
       !metric(w)||!allFit(target)||!look(held,&d)||!clean(&d))return 0;
    if(!gdiCache(held,w,200,m)||!userCache(w,200,m)||m->gap!=gap||
       m->caps[26]!=(WORD)w||m->caps[30]!=(WORD)w){unlock(m);return 0;}
    return 1;
}
static int change(LOCKMAP *m,int w){
    WORD FAR *u=m->ud;
    RECT verify;
    if(!u||!m->caps||!m->screen||!shape(0)||width(w)!=w)return 0;
    m->caps[4]=m->caps[26]=m->caps[30]=w;
    u[0x009a/2]=w;u[0x00ba/2]=w;u[0x0a10/2]=w;
    u[0x0826/2]=w+2*m->fx;u[0x0832/2]=w+2*m->fx;u[0x083e/2]=w;
    SetRectRgn(m->screen,0,0,w,200);
    if(GetRgnBox(m->screen,&verify)!=SIMPLEREGION||!dims(&verify,w,200)||!setVis(held,m->screen))return 0;
    SetWindowPos(GetDesktopWindow(),0,0,0,w,200,SWP_NOMOVE|SWP_NOACTIVATE|SWP_NOZORDER);
    ClipCursor(0);
    return 1;
}
static int validate(int w){
    HDC fresh;
    RECT r;
    int ok;
    if(!metric(w)||!gdiCache(held,w,200,0)||!userCache(w,200,0))return 0;
    fresh=GetDC(0);
    if(!fresh)return 0;
    ok=gdiCache(fresh,w,200,0)&&GetClipBox(fresh,&r)==SIMPLEREGION&&dims(&r,w,200);
    ReleaseDC(0,fresh);
    return ok;
}
static int nativeInk(int w,int x,int y){
    WORD row=(y&1)*8192+(y/2)*80;
    if(w==320)return (vram[row+x/4]>>(6-2*(x&3)))&3;
    return (vram[row+x/8]>>(7-(x&7)))&1;
}
static int cursorWitness(int w){
    int x=w-1,y=199,before=nativeInk(w,x,y),during,after;
    POINT p;
    SetCursorPos(x,y);GetCursorPos(&p);
    if(p.x!=x||p.y!=y)return 0;
    move(x,y);
    if(!shape((LPVOID)&cur))return 0;
    during=nativeInk(w,x,y);
    if(!shape(0))return 0;
    after=nativeInk(w,x,y);
    return during==(before^(w==320?3:1))&&after==before;
}
static int capture(char *file){
    HFILE f=_lcreat(file,0);UINT n;
    if(f==HFILE_ERROR)return 0;
    n=_lwrite(f,(LPVOID)vram,16384U);
    _lclose(f);return n==16384U;
}
int PASCAL WinMain(HINSTANCE h,HINSTANCE prev,LPSTR cmd,int show){
    HMODULE dr,gd,us,ke;
    WNDCLASS wc;
    HWND edit;
    LOCKMAP map;
    COLORREF white=RGB(255,255,255),black=RGB(0,0,0);
    char text[20];
    int nearSize,farSize;
    if(prev||(GetWinFlags()&WF_PMODE)||GetPrivateProfileInt("Test","Owned",0,"C:\\CGCHECK.INI")!=1||
       GetModuleHandle("PROGMAN")||GetModuleHandle("TSHELL"))return 1;
    logf=_lcreat("C:\\CGCHECK.LOG",0);
    if(logf==HFILE_ERROR)return 2;
    dr=GetModuleHandle("DISPLAY");gd=GetModuleHandle("GDI");us=GetModuleHandle("USER");ke=GetModuleHandle("KERNEL");
    width=(Command)tied(dr,"CgMonoWidth",534);
    count=(TaskCount)tied(ke,"GETNUMTASKS",152);
    setVis=(Visible)tied(gd,"SELECTVISRGN",105);
    place=(ReadPlacement)tied(us,"GETINTERNALWINDOWPOS",460);
    shape=(Shape)GetProcAddress(dr,MAKEINTRESOURCE(102));
    move=(Move)GetProcAddress(dr,MAKEINTRESOURCE(103));
    need("MONO_ID",width&&count&&setVis&&place&&shape&&move&&width(0)==0x4d43&&count()==1);
    if(!good)goto done;
    held=GetDC(0);
    if(!held){good=0;goto done;}
    ShowCursor(FALSE);shape(0);
    gap=200-GetSystemMetrics(SM_CYFULLSCREEN);
    need("MONO_640_STOCK",gap==16&&validate(640));
    if(!good)goto release;
    memset(&wc,0,sizeof(wc));wc.lpfnWndProc=TestWnd;wc.hInstance=h;wc.lpszClassName="CgaMonoOwned";
    if(!RegisterClass(&wc)){good=0;goto release;}
    inside=CreateWindow("CgaMonoOwned","Two CGA modes",WS_OVERLAPPEDWINDOW,8,12,140,60,0,0,h,0);
    if(!inside){good=0;goto release;}
    edit=CreateWindow("EDIT","Own Win3 edit A",WS_CHILD|WS_VISIBLE,1,3,100,15,inside,0,h,0);
    if(!edit){good=0;goto release;}
    ShowWindow(inside,SW_SHOW);UpdateWindow(inside);UpdateWindow(edit);
    need("MONO_MODE_PAIR_REFUSAL",width(160)==0&&validate(640));
    need("MONO_640_INKS",SetPixel(held,319,158,white)==white&&
        SetPixel(held,320,158,white)==white&&SetPixel(held,318,159,black)==black&&
        nativeInk(640,319,158)==1&&nativeInk(640,320,158)==1&&nativeInk(640,318,159)==0);
    need("MONO_640_CURSOR",cursorWitness(640));
    need("MONO_RAW_BASE",capture("C:\\CGBEF.BIN"));
    if(!good||!admit(&map,640,320)){good=0;goto release;}
    nearSize=change(&map,320)&&validate(320);
    need("MONO_320_STOCK",nearSize);
    if(nearSize){
        need("MONO_320_INKS_AND_CLIP",nativeInk(320,319,158)==3&&nativeInk(320,318,159)==0&&
          GetPixel(held,319,158)==white&&GetPixel(held,320,158)==0xffffffffUL);
        need("MONO_320_CURSOR",cursorWitness(320));
        need("MONO_APP_320",IsWindow(edit)&&GetWindowText(edit,text,sizeof(text))==15&&!lstrcmp(text,"Own Win3 edit A"));
        need("MONO_RAW_320",capture("C:\\CGHOME.BIN"));
    }
    farSize=change(&map,640)&&validate(640);
    unlock(&map);
    need("MONO_640_RETURN",farSize&&GetPixel(held,320,158)==white&&cursorWitness(640));
    need("MONO_APP_SAME",IsWindow(inside)&&IsWindow(edit)&&GetParent(edit)==inside);
    need("MONO_RAW_RETURN",capture("C:\\CGAFT.BIN"));
    DestroyWindow(inside);
release:
    shape(0);
    ShowCursor(TRUE);
    ReleaseDC(0,held);
done:
    line("PASS",good);_lclose(logf);ExitWindows(0,0);return 0;
}
