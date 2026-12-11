#define WINVER 0x0300
#include <windows.h>
/* Real-mode Win 3.0 Native display test. GDI/USER are queried rather than inferred.
 * Our private driver selects BIOS 08h (160px) or 09h (320px) at physical Enable.
 * Tests run only in a disposable emulator guest. */
#define TEST_TIMER 1

static HWND upper, lower, calc, clockwin, cookieApp;
static HDC display;
static HINSTANCE appInst;
static int layoutReady;
static int rejectTest;
static int rollbackTest, lateRollback;
static HDC heldWide;
static HDC privateDC;
static int wideState;
static HWND companion;
static RECT savedNormal;
static FARPROC savedProc;
static HFILE logFile = HFILE_ERROR;
static int phase, reduced, changes;
static int homeWidth=320;
static HWND switchButton, closeButton, widthLabel;
#define ID_WIDTH_SWITCH 210
#define ID_WIDTH_CLOSE 211
#define ID_WIDTH_LABEL 212
static void near refreshPanel(void)
{
    if(widthLabel)SetWindowText(widthLabel,reduced ? "Now: 640 x 200" : "Now: 320 x 200");
    if(switchButton)SetWindowText(switchButton,reduced ? "F5: To 320" : "F5: To 640");
}
static int keyMode, keyQA, keyStep, busy, standalone, keepWidth;
static void near logLine(LPSTR text)
{
    if(logFile!=HFILE_ERROR){
        _lwrite(logFile,text,lstrlen(text));_lclose(logFile);
        logFile=_lopen("C:\\VIEWQA.LOG",OF_WRITE);
        if(logFile!=HFILE_ERROR)_llseek(logFile,0L,2);
    }
}
static void near paintPanel(HWND h)
{
    PAINTSTRUCT p;
    RECT r;
    HBRUSH b;
    HDC dc=BeginPaint(h,&p);
    GetClientRect(h,&r);
    b=CreateSolidBrush(standalone ? RGB(255,255,255) : (h==upper?RGB(255,0,0):RGB(0,255,0)));
    if(b){FillRect(dc,&r,b);DeleteObject(b);}
    if(keyMode && h==upper && !standalone){
        SetBkMode(dc,TRANSPARENT);
        SetTextColor(dc,RGB(255,255,255));
        TextOut(dc,2,2,"F5: switch  Esc: close",22);
    }
    EndPaint(h,&p);
}
static HWND near findNew(UINT run, LPSTR name)
{
    HWND h;
    if(run<=32) return 0;
    for(h=GetWindow(GetDesktopWindow(),GW_CHILD);h;h=GetWindow(h,GW_HWNDNEXT)){
        char title[40];
        GetWindowText(h,title,sizeof(title));
        if(!lstrcmpi(title,name))return h;
    }
    return 0;
}
/* Distinguish display capabilities (GDI), screen metrics (USER) and
 * desktop window geometry. Never infer one from the other. */
typedef UINT (FAR PASCAL *MET)(WORD);
typedef void (FAR PASCAL *CYCLE)(void);
typedef UINT (FAR PASCAL *INQ)(LPVOID,WORD,LPSTR,LPSTR,LPVOID);
static MET probe;
static INQ query;
static CYCLE disableOEM,enableOEM;
static WORD testInfo[128];

static unsigned near vcolor(unsigned width,unsigned x,unsigned y)
{
    unsigned off=(width==640)?(unsigned)y*320u+(unsigned)x/2u:
       ((unsigned)y&3u)*8192u+((unsigned)y/4u)*160u+(unsigned)x/2u;
    volatile unsigned char FAR *v=(volatile unsigned char FAR *)(width==640?0xa0000000L:0xb8000000L);
    unsigned char packed=v[off];
    return (x&1)?packed&15:packed>>4;
}
static void near resizeUser(int w)
{
    RECT r;
    SetWindowPos(GetDesktopWindow(),0,0,0,w,200,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
    if(w==640)ClipCursor(NULL);
    else { SetRect(&r,0,0,w,200);ClipCursor(&r); }
    /* A standalone switch repairs USER/GDI caches after this helper. Do
     * not paint controls synchronously while the caches disagree. */
    InvalidateRect(upper,NULL,TRUE);if(!standalone)UpdateWindow(upper);
    if(lower){InvalidateRect(lower,NULL,TRUE);UpdateWindow(lower);}
}
static void near traceInquiry(int step)
{
    char line[140];
    wsprintf(line,"INQ phase=%d step=%d n=%u first=%04x:%04x>%04x:%04x last=%04x:%04x>%04x:%04x\r\n",
        phase,step,probe(1),probe(11),probe(10),probe(13),probe(12),
        probe(15),probe(14),probe(17),probe(16));
    logLine(line);
}
/* Track exactly where the tested GDI reads the current display width.
 * Refuse any changed code shape. Never write to Windows memory. */
static void near traceCaps(HDC dc,int kind)
{
    static const unsigned char expected[]={
        0x8b,0x5e,0x08,0x0b,0xdb,0x74,0x16,0x8b,0x1f,0x8b,0x5f,0x32,
        0x81,0x3f,0x00,0x03
    };
    const unsigned char FAR *code;
    const unsigned short FAR *word;
    FARPROC f;
    WORD gseg,buffer,handle,table,version,x,y;
    unsigned i;
    char line[320];
    if(!dc)return;
    f=GetProcAddress(GetModuleHandle("GDI"),"GETDEVICECAPS");
    if(!f || LOWORD((DWORD)f)!=0x3c74 || HIWORD((DWORD)f)!=probe(11)){
        wsprintf(line,"CACHE p=%d kind=%d refused entry %04x:%04x\r\n",
            phase,kind,HIWORD((DWORD)f),LOWORD((DWORD)f));logLine(line);return;
    }
    code=(const unsigned char FAR *)f;
    for(i=0;i<sizeof(expected);++i)if(code[0x12+i]!=expected[i])return;
    wsprintf(line,"CACHEENTRY p=%d kind=%d %02x %02x %02x %02x %02x\r\n",
        phase,kind,code[0],code[1],code[2],code[7],code[8]);logLine(line);
    if(code[0]!=0xb8 || code[7]!=0x1e || code[8]!=0x8e || code[9]!=0xd8)return;
    gseg=code[1]+((WORD)code[2]<<8);
    buffer=probe(12);
    if(!gseg || gseg>=0x9000 || (WORD)dc>0xfffd)return;
    word=(const unsigned short FAR *)MAKELONG((WORD)dc,gseg);
    handle=*word;
    if(!handle || handle>0xffcb)return;
    word=(const unsigned short FAR *)MAKELONG(handle+0x32,gseg);
    table=*word;
    if(!table || table>0xfff4)return;
    word=(const unsigned short FAR *)MAKELONG(table,gseg);
    version=word[0];x=word[4];y=word[5];
    wsprintf(line,"CACHE p=%d kind=%d DS=%04x HDC=%04x OBJ=%04x CAPS=%04x START=%04x version=%04x size=%ux%u match=%u\r\n",
        phase,kind,gseg,dc,handle,table,buffer,version,x,y,
        (int)x==GetDeviceCaps(dc,HORZRES) && (int)y==GetDeviceCaps(dc,VERTRES));
    logLine(line);
    /* Exact stock build and observed display-only cache; disposable guest.
     * GetDeviceCaps is the independent check for both the old and new value.
     * Do not touch any USER/clip state in this experiment. */
    if(kind==0 && phase>=2 && table==buffer && version==0x0300 && y==200 &&
       (int)x==GetDeviceCaps(dc,HORZRES) && y==GetDeviceCaps(dc,VERTRES) &&
       (x==320 || x==640)){
        unsigned short FAR *width=(unsigned short FAR *)MAKELONG(table+8,gseg);
        unsigned requested=phase==2 ? 640 : 320;
        if((phase==2 && x==320) || (phase==3 && x==640)){
            *width=requested;
            wsprintf(line,"CACHEWRITE p=%d old=%u requested=%u public=%u\r\n",
                phase,x,requested,GetDeviceCaps(dc,HORZRES));logLine(line);
        }
    }
}

static void near checkHeldPixel(HDC dc, int x, int y)
{
    HGLOBAL copy=GlobalAlloc(GMEM_MOVEABLE,32768L);
    unsigned char FAR *stash=GlobalLock(copy);
    volatile unsigned char FAR *vram=(unsigned char FAR *)0xb8000000L;
    unsigned i,changed=0,first=0xffff;
    RECT clip;
    COLORREF rc, prior, after;
    char row[140];
    if(stash){
        GetClipBox(dc,&clip);
        for(i=0;i<32768U;i++)stash[i]=vram[i];
        prior=GetPixel(dc,x,y);
        rc=SetPixel(dc,x,y,RGB(255,0,255));
        after=GetPixel(dc,x,y);
        if(prior!=0xffffffffUL && after!=prior)SetPixel(dc,x,y,prior);
        for(i=0;i<32768U;i++){
            if(stash[i]!=vram[i]){
                if(first==0xffff)first=i;
                changed++;
                vram[i]=stash[i];
            }
        }
        wsprintf(row,"HELDPIX x=%d y=%d caps=%d clip=%d visible=%d result=%08lx writes=%u first=%04x\r\n",
                 x,y,GetDeviceCaps(dc,HORZRES),clip.right,PtVisible(dc,x,y)!=0,rc,changed,first);
        logLine(row);
        wsprintf(row,"HELDSHADOW x=%d y=%d prior=%08lx after=%08lx\r\n",x,y,prior,after);
        logLine(row);
        GlobalUnlock(copy);
    }
    if(copy)GlobalFree(copy);
}

static void near screenDCCensus(unsigned userdata,HRGN visible)
{
    HMODULE user=GetModuleHandle("USER");
    FARPROC a=GetProcAddress(user,MAKEINTRESOURCE(168));
    SEGINFO code;
    const unsigned char FAR *base;
    const unsigned char init[]={0xbf,0x1e,0x06,0x2b,0xf6,0xa1,0x4e,0x07,0x89,0x05};
    const unsigned char stride[]={0x83,0xc7,0x12,0xa3,0x4e,0x07,0x46,0x83,0xfe,0x05,0x7c,0xbf};
    typedef int (FAR PASCAL *VISFN)(HDC,HRGN);
    VISFN selectVis=(VISFN)GetProcAddress(GetModuleHandle("GDI"),MAKEINTRESOURCE(105));
    unsigned i,j;
    char row[150];
    code.h=0;code.cbSegment=0;
    if(a)GetCodeInfo(a,&code);
    base=(code.h && code.cbSegment==0x2234)?GlobalLock(code.h):0;
    if(!base)return;
    for(j=0;j<sizeof(init) && base[0x2e2+j]==init[j];j++){}
    i=j==sizeof(init);
    for(j=0;i && j<sizeof(stride);j++)i=base[0x31c+j]==stride[j];
    GlobalUnlock(code.h);
    if(!i)return;
    for(i=0;i<5;i++){
        const unsigned char FAR *q=(const unsigned char FAR *)MAKELONG(0x61e+18*i,userdata);
        const unsigned short FAR *w=(const unsigned short FAR *)q;
        RECT r;
        int kind=0;
        SetRect(&r,0,0,0,0);
        if(w[2])kind=GetClipBox((HDC)w[2],&r);
        if(visible && selectVis && w[2] && w[1]==0 && w[7]==0 && q[6]==0x41 &&
           q[7] && kind>0 && GetDeviceCaps((HDC)w[2],TECHNOLOGY)==DT_RASDISPLAY){
            int oldRight=r.right;
            int result=selectVis((HDC)w[2],visible);
            kind=GetClipBox((HDC)w[2],&r);
            wsprintf(row,"DCAUTO p=%d dc=%u before=%d now=%d,%d..%d,%d select=%d held=%d startup=%d\r\n",
                     phase,w[2],oldRight,r.left,r.top,r.right,r.bottom,result,
                     w[2]==heldWide,w[2]==display);
            logLine(row);
        }
        wsprintf(row,"DCCACHE p=%d i=%u dc=%u target=%04x rel=%04x flags=%02x refs=%u clip=%d,%d..%d,%d kind=%d startup=%d held=%d private=%d\r\n",
                  phase,i,w[2],w[1],w[7],q[6],q[7],r.left,r.top,r.right,r.bottom,kind,
                  w[2]==display,w[2]==heldWide,w[2]==privateDC);
        logLine(row);
    }
}
/* GETSYSTEMMETRICS(0) in this exact stock real-mode USER leaves
 * its data segment in ES. Loading verified code can move that segment;
 * an old return value is not a valid selector for the later table access. */
static int near sampleUser(WORD *data,WORD *width)
{
    static const unsigned char signature[]={0x8e,0xc0,0x1f,0x58,0x26,0x8b,0x87,0x9a,0,0xcb};
    FARPROC f=GetProcAddress(GetModuleHandle("USER"),MAKEINTRESOURCE(179));
    const unsigned char FAR *code=(const unsigned char FAR *)f;
    WORD segment=0,reported=0,i;
    if(!f || LOWORD((DWORD)f)!=0x1e14 || (GetWinFlags()&WF_PMODE))return 0;
    /* Resolve once more after the public check, before examining the entry. */
    f=GetProcAddress(GetModuleHandle("USER"),MAKEINTRESOURCE(179));
    code=(const unsigned char FAR *)f;
    if(!f || LOWORD((DWORD)f)!=0x1e14)return 0;
    for(i=0;i<sizeof(signature);i++)if(code[0x15+i]!=signature[i])return 0;
    _asm {
        xor ax,ax
        push ax
        call dword ptr f
        mov reported,ax
        mov segment,es
    }
    if(!segment || segment>=0x9000)return 0;
    *data=segment;*width=reported;return 1;
}
static HGLOBAL near pinUser(WORD *data,WORD *width)
{
    WORD before=0,w=0,fresh=0;
    HGLOBAL handle;
    DWORD mapped;
    LPSTR locked;
    if(!sampleUser(&before,&w))return 0;
    mapped=GlobalHandle(before);
    if(HIWORD(mapped)!=before || !LOWORD(mapped))return 0;
    handle=(HGLOBAL)LOWORD(mapped);
    locked=GlobalLock(handle);
    if(!locked)return 0;
    /* 0a1a is the highest verified USER table slot this code accesses. */
    if(LOWORD((DWORD)locked) || GlobalSize(handle)<0x0a1cUL ||
       !sampleUser(&fresh,width) || fresh!=HIWORD((DWORD)locked) || *width!=w){
        GlobalUnlock(handle);return 0;
    }
    *data=fresh;return handle;
}
static int near userDefaults(WORD userdata,WORD reported,WORD want,int apply)
{
    HMODULE user=GetModuleHandle("USER");
    FARPROC a=GetProcAddress(user,MAKEINTRESOURCE(168));
    FARPROC b=GetProcAddress(user,MAKEINTRESOURCE(56));
    SEGINFO sa,sb;
    const unsigned char FAR *abase;
    const unsigned char FAR *bbase;
    const unsigned char FAR *init;
    const unsigned char FAR *copy;
    const unsigned char initsig[]={0xa1,0x7a,0x0b,0xd1,0xe0,0x03,0x06,0x10,0x0a,0xa3,0x26,0x08,
        0xa1,0x82,0x0b,0xd1,0xe0,0x03,0x06,0x1a,0x0a,0xa3,0x28,0x08};
    const unsigned char copysig[]={0xa1,0x26,0x08,0x8b,0x16,0x28,0x08,0xa3,0xa8,0x07};
    const unsigned char tracksig[]={0xa1,0x32,0x08,0x8b,0x16,0x34,0x08,0xa3,0xb4,0x07};
    unsigned short FAR *dims=(unsigned short FAR *)MAKELONG(0x0a10,userdata);
    unsigned short FAR *max=(unsigned short FAR *)MAKELONG(0x0826,userdata);
    unsigned short FAR *track=(unsigned short FAR *)MAKELONG(0x0832,userdata);
    unsigned j, valid=0;
    WORD fx=GetSystemMetrics(SM_CXFRAME),fy=GetSystemMetrics(SM_CYFRAME);
    sa.h=sb.h=0;sa.cbSegment=sb.cbSegment=0;
    if(a) GetCodeInfo(a,&sa);
    if(b) GetCodeInfo(b,&sb);
    abase=(sa.h && sa.cbSegment==0x2234)?GlobalLock(sa.h):0;
    /* This code segment is discardable. TStart can leave it
     * unloaded. Invoke its documented setter with the current
     * value to page it in without changing the blink rate. */
    if(!abase && sa.h && sa.cbSegment==0x2234){
        SetCaretBlinkTime(GetCaretBlinkTime());
        GetCodeInfo(a,&sa);
        if(sa.h && sa.cbSegment==0x2234)abase=GlobalLock(sa.h);
    }
    FindWindow(0,"__SL2_layout_probe__");
    b=GetProcAddress(user,MAKEINTRESOURCE(56));
    if(b)GetCodeInfo(b,&sb);
    bbase=(sb.h && sb.cbSegment==0x1e9e)?GlobalLock(sb.h):0;
    init=abase?abase+0x1fdf:0;
    copy=bbase?bbase+0x1998:0;
    valid=init && copy;
    for(j=0;valid && j<sizeof(initsig);j++)valid=init[j]==initsig[j];
    for(j=0;valid && j<sizeof(copysig);j++)valid=copy[j]==copysig[j];
    for(j=0;valid && j<sizeof(tracksig);j++)valid=copy[0x6c+j]==tracksig[j];
    if(valid){
        WORD current=0, width=0;
        /* The caller holds the measured USER data block locked. Recheck
         * identity after all discardable code is loaded before touching it. */
        valid=sampleUser(&current,&width) && current==userdata &&
              width==(apply?want:reported);
    }
    /* Two observed stock Win3.0 frame profiles. Check the exact current
     * extents in both tables before writing, not a hard-coded border. */
    valid=valid && ((fx==2 && fy==2)||(fx==4 && (fy==4||fy==2))||(fx==8 && fy==4)) &&
          dims[0]==reported && dims[5]==200 &&
          max[0]==reported+2*fx && track[0]==reported+2*fx &&
          max[1]==200+2*fy && track[1]==200+2*fy;
    if(!valid||apply){
        char row[158];
        wsprintf(row,"DEFAULTS apply=%d code=%u/%u old=%u new=%u fx=%u fy=%u data=%u,%u max=%u,%u track=%u,%u valid=%u\r\n",
            apply,abase!=0,bbase!=0,reported,want,fx,fy,dims[0],dims[5],max[0],max[1],track[0],track[1],valid);
        logLine(row);
    }
    if(valid && apply){
        dims[0]=want;
        max[0]=track[0]=want+2*fx;
    }
    if(bbase)GlobalUnlock(sb.h);
    if(abase)GlobalUnlock(sa.h);
    return valid;
}
static void near traceUser(void)
{
    FARPROC f;
    const unsigned short FAR *m;
    WORD userdata=0,reported=0;
    HGLOBAL lock;
    char msg[150];
    layoutReady=0;
    lock=pinUser(&userdata,&reported);
    if(!lock)return;
    f=GetProcAddress(GetModuleHandle("USER"),MAKEINTRESOURCE(179));
    if(!f){GlobalUnlock(lock);return;}
    m=(const unsigned short FAR *)MAKELONG(0x009a,userdata);
    wsprintf(msg,"USERCACHE p=%d DS=%04x name=%u direct=%ux%u match=%u\r\n",
        phase,userdata,reported,m[0],m[1],
        reported==m[0] && GetSystemMetrics(SM_CYSCREEN)==(int)m[1]);
    logLine(msg);
    {
        /* CLIPCURSOR's NULL path passes USER DGROUP:083a. Both pointers
         * need their own FAR declaration under the Microsoft C memory model. */
        FARPROC clipfn=GetProcAddress(GetModuleHandle("USER"),(LPCSTR)MAKELONG(16,0));
        const unsigned char FAR *cl=(const unsigned char FAR *)clipfn;
        const unsigned short FAR *r;
        const unsigned char path[]={0x75,0x05,0xb9,0x3a,0x08,0x1e,0x07};
        unsigned j;
        if(clipfn && LOWORD((DWORD)clipfn)==0x4d0c && HIWORD((DWORD)clipfn)==HIWORD((DWORD)f)){
            for(j=0;j<sizeof(path);j++)if(cl[0x0c+j]!=path[j])break;
            if(j==sizeof(path)){
                r=(const unsigned short FAR *)MAKELONG(0x083a,userdata);
                wsprintf(msg,"USERCLIP p=%d rect=%u,%u..%u,%u\r\n",
                    phase,r[0],r[1],r[2],r[3]);logLine(msg);
                if(phase>=2 && r[0]==0 && r[1]==0 && r[3]==200 &&
                   (phase==2 ? r[2]==320 : r[2]==640)){
                    unsigned short FAR *x=(unsigned short FAR *)MAKELONG(0x083e,userdata);
                    *x=(phase==2)?640:320;
                    wsprintf(msg,"USERCLIPWRITE p=%d right=%u\r\n",phase,*x);
                    logLine(msg);
                }
            }
        }
    }
    if(phase>=2 && reported==m[0] && m[1]==200 &&
       GetSystemMetrics(SM_CYSCREEN)==200 && GetSystemMetrics(SM_CXSCREEN)==(int)reported &&
       ((phase==2 && reported==320) || (phase==3 && reported==640))){
        unsigned short FAR *width=(unsigned short FAR *)MAKELONG(0x009a,userdata);
        POINT before, after;
        RECT clip;
        HDC newdc;
        WORD want=(phase==2)?640:320;
        *width=want;
        {
            /* The verified GETSYSTEMMETRICS implementation indexes the
             * same WORD table for all metrics. Validate both dimensions
             * against public getters before the width-only experiment. */
            unsigned short FAR *full=width+SM_CXFULLSCREEN;
            if(full[0]==reported && full[1]==184 &&
               GetSystemMetrics(SM_CXFULLSCREEN)==(int)full[0] &&
               GetSystemMetrics(SM_CYFULLSCREEN)==(int)full[1]){
                *full=want;
                wsprintf(msg,"FULLWRITE p=%d old=%u new=%d\r\n",
                    phase,reported,GetSystemMetrics(SM_CXFULLSCREEN));
                logLine(msg);
            }
        }
        layoutReady=userDefaults(userdata,reported,want,1);
        if(layoutReady)wsprintf(msg,"DEFAULTWRITE p=%d desktop=%u\r\n",phase,want);
        else wsprintf(msg,"DEFAULTREFUSE p=%d\r\n",phase);
        logLine(msg);
        GetCursorPos(&before);ClipCursor(NULL);SetCursorPos(200,100);
        GetCursorPos(&after);SetCursorPos(before.x,before.y);
        newdc=GetDC(0);
        SetRect(&clip,0,0,0,0);
        if(newdc){GetClipBox(newdc,&clip);ReleaseDC(0,newdc);}
        wsprintf(msg,"USERWRITE p=%d old=%u requested=%u public=%u cursor=%d freshClip=%d\r\n",
            phase,reported,want,GetSystemMetrics(SM_CXSCREEN),after.x,clip.right);
        logLine(msg);
    }

    {
        /* USER's GetDC zero-window path obtains this HRGN. Guard the
         * exact instructions (including the zero-window branch) and verify
         * previous geometry via GDI before touching the region. */
        const unsigned char regionpath[]={
            0x8b,0x3e,0xfc,0x07,0x8b,0x5e,0x08,0x8b,0x77,0x02,
            0x0b,0xf6,0x75,0x07,0x8b,0x3e,0x1a,0x06,0xe9,0x5b,0x01};
        const unsigned char FAR *path=(const unsigned char FAR *)MAKELONG(0x16a4,HIWORD((DWORD)f));
        const unsigned short FAR *slot=(const unsigned short FAR *)MAKELONG(0x061a,userdata);
        RECT rg;
        HRGN screen;
        int kind, saved=0;
        HDC dc;
        unsigned j;
        for(j=0;j<sizeof(regionpath);j++)if(path[j]!=regionpath[j])break;
        if(j==sizeof(regionpath)){
            screen=(HRGN)*slot;
            if(phase!=1)screenDCCensus(userdata,0);
            kind=GetRgnBox(screen,&rg);
            wsprintf(msg,"SCREENREG p=%d kind=%d bounds=%d,%d..%d,%d\r\n",
                     phase,kind,rg.left,rg.top,rg.right,rg.bottom);
            logLine(msg);
            if(layoutReady && phase>=2 && kind==SIMPLEREGION && rg.left==0 && rg.top==0 && rg.bottom==200 &&
               rg.right==(phase==2?320:640) && reported==rg.right){
                SetRectRgn(screen,0,0,phase==2?640:320,200);
                screenDCCensus(userdata,screen);
                kind=GetRgnBox(screen,&rg);
                dc=GetDC(0);
                if(dc){
                    RECT cr;
                    GetClipBox(dc,&cr);
                    saved=cr.right;
                    if(!standalone && phase==2 && saved==640 && PtVisible(dc,300,20)){
                        unsigned before=vcolor(640,300,20), painted, restored;
                        COLORREF prev=GetPixel(dc,300,20);
                        if(prev!=0xffffffffUL){
                            SetPixel(dc,300,20,before==12?RGB(0,255,0):RGB(255,0,0));
                            painted=vcolor(640,300,20);
                            SetPixel(dc,300,20,prev);
                            restored=vcolor(640,300,20);
                            wsprintf(msg,"SCREENPIX before=%u painted=%u restored=%u\r\n",
                                     before,painted,restored);
                            logLine(msg);
                        }
                    }
                    if(phase==3){
                        wsprintf(msg,"SCREENCLOSED right=%d visible300=%d\r\n",
                                 saved,PtVisible(dc,300,20)!=0);
                        logLine(msg);
                    }
                    if(!standalone && phase==2 && saved==640){
                        heldWide=dc;
                        IntersectClipRect(heldWide,7,4,310,101);
                        wideState=SaveDC(heldWide);
                    }else ReleaseDC(0,dc);
                }
                wsprintf(msg,"SCREENREGWRITE p=%d kind=%d region=%d newDC=%d\r\n",
                         phase,kind,rg.right,saved);
                logLine(msg);
            }
        }
    }
    GlobalUnlock(lock);
}
static void near clipClassify(void)
{
    HWND h, desk=GetDesktopWindow();
    HDC dc,wnd;
    RECT r, dr;
    POINT pt;
    char row[180];
    int isvis, before, after, clip;
    /* After the width/cursor tests have changed the screen, compare the
     * desktop's window DC to a top-level window created in the new area. */
    dc=GetWindowDC(desk);
    if(dc){
        GetClipBox(dc,&r);
        wsprintf(row,"DESKWINDOWDC clip=%d,%d..%d,%d visible230=%d\r\n",
            r.left,r.top,r.right,r.bottom,!!PtVisible(dc,230,100));
        logLine(row);
        ReleaseDC(desk,dc);
    }
    h=CreateWindow("ViewQaPanel","RightEdge",WS_POPUP|WS_VISIBLE,
          206,90,45,34,0,0,GetWindowWord(upper,GWW_HINSTANCE),NULL);
    if(!h){logLine("NEWWIN refused\r\n");return;}
    SetWindowPos(h,HWND_TOP,206,90,45,34,SWP_SHOWWINDOW|SWP_NOACTIVATE);
    GetWindowRect(h,&dr);
    pt.x=230;pt.y=100;
    before=vcolor(640,230,100);
    InvalidateRect(h,NULL,TRUE);
    UpdateWindow(h);
    after=vcolor(640,230,100);
    wnd=GetDC(h);
    if(wnd){
        clip=GetClipBox(wnd,&r);
        isvis=!!PtVisible(wnd,24,10);
        ReleaseDC(h,wnd);
        wsprintf(row,"NEWWIN pos=%d,%d..%d,%d kind=%d clip=%d,%d..%d,%d vis=%d hits=%d raw=%d,%d\r\n",
            dr.left,dr.top,dr.right,dr.bottom,clip,r.left,r.top,r.right,r.bottom,
            isvis,WindowFromPoint(pt)==h,before,after);
        logLine(row);
    }
    DestroyWindow(h);
    {
        HDC held=GetDC(upper);
        RECT home, moved, hc, nc;
        int holdKind=0, newKind=0;
        GetWindowRect(upper,&home);
        SetWindowPos(upper,HWND_TOP,206,90,45,34,SWP_SHOWWINDOW|SWP_NOACTIVATE);
        GetWindowRect(upper,&moved);
        InvalidateRect(upper,NULL,TRUE);
        UpdateWindow(upper);
        if(held){holdKind=GetClipBox(held,&hc);ReleaseDC(upper,held);}
        wnd=GetDC(upper);
        if(wnd){newKind=GetClipBox(wnd,&nc);ReleaseDC(upper,wnd);}
        wsprintf(row,"EXISTING pos=%d,%d..%d,%d oldKind=%d newKind=%d clip=%d,%d..%d,%d draw=%d hit=%d\r\n",
            moved.left,moved.top,moved.right,moved.bottom,holdKind,newKind,
            newKind?nc.left:0,newKind?nc.top:0,newKind?nc.right:0,newKind?nc.bottom:0,
            vcolor(640,230,100),WindowFromPoint(pt)==upper);
        logLine(row);
        SetWindowPos(upper,0,home.left,home.top,home.right-home.left,home.bottom-home.top,
            SWP_NOZORDER|SWP_NOACTIVATE);
        InvalidateRect(upper,NULL,TRUE);
        UpdateWindow(upper);
    }
    {
        RECT home, moved;
        int raw;
        GetWindowRect(lower,&home);
        MoveWindow(lower,206,90,45,34,TRUE);
        GetWindowRect(lower,&moved);
        InvalidateRect(lower,NULL,TRUE);
        UpdateWindow(lower);
        raw=vcolor(640,230,100);
        wsprintf(row,"MOVELOWER rc=%d,%d..%d,%d draw=%d hit=%d\r\n",
           moved.left,moved.top,moved.right,moved.bottom,raw,WindowFromPoint(pt)==lower);
        logLine(row);
        MoveWindow(lower,home.left,home.top,home.right-home.left,home.bottom-home.top,TRUE);
    }
}
static void near cookieStatus(int stage)
{
    RECT r,cl;
    char row[128];
    unsigned char data[12];
    HFILE save;
    int got;
    if(!IsWindow(cookieApp)){logLine("COOKIE not running\r\n");return;}
    GetWindowRect(cookieApp,&r);GetClientRect(cookieApp,&cl);
    SendMessage(cookieApp,WM_COMMAND,102,0L);
    save=_lopen("C:\\COOKIE.SAV",OF_READ);
    got=(save==HFILE_ERROR)?-1:_lread(save,(LPSTR)data,12);
    if(save!=HFILE_ERROR)_lclose(save);
    wsprintf(row,"COOKIE st=%d hwnd=%u max=%u rect=%d,%d..%d,%d client=%dx%d save=%d scorelo=%u cps=%u\r\n",
        stage,cookieApp,IsZoomed(cookieApp),r.left,r.top,r.right,r.bottom,cl.right,cl.bottom,got,
        got==12?(data[4]+(data[5]<<8)):0,got==12?(data[8]+(data[9]<<8)):0);
    logLine(row);
}

LRESULT FAR PASCAL _export ObserveSize(HWND h, UINT msg, WPARAM w, LPARAM l)
{
    MINMAXINFO FAR *mm=(MINMAXINFO FAR *)l;
    int maxX, maxY, trackX, trackY;
    LRESULT rc;
    char row[120];
    if(msg!=WM_GETMINMAXINFO || !mm) return CallWindowProc(savedProc,h,msg,w,l);
    maxX=mm->ptMaxSize.x; maxY=mm->ptMaxSize.y;
    trackX=mm->ptMaxTrackSize.x; trackY=mm->ptMaxTrackSize.y;
    rc=CallWindowProc(savedProc,h,msg,w,l);
    wsprintf(row,"MINMAX p=%d cookie=%d in=%dx%d/%dx%d out=%dx%d/%dx%d\r\n",
        phase,h==cookieApp,maxX,maxY,trackX,trackY,
        mm->ptMaxSize.x,mm->ptMaxSize.y,mm->ptMaxTrackSize.x,mm->ptMaxTrackSize.y);
    logLine(row);
    return rc;
}

static void near cycleMax(HWND h)
{
    FARPROC observer=MakeProcInstance((FARPROC)ObserveSize,appInst);
    FARPROC original=(FARPROC)GetWindowLong(h,GWL_WNDPROC);
    if(observer && original){
        savedProc=original;
        SetWindowLong(h,GWL_WNDPROC,(LONG)observer);
    }
    ShowWindow(h,SW_RESTORE);
    ShowWindow(h,SW_SHOWMAXIMIZED);
    UpdateWindow(h);
    if(observer && original && IsWindow(h))
        SetWindowLong(h,GWL_WNDPROC,(LONG)original);
    if(observer)FreeProcInstance(observer);
    savedProc=0;
}


static void near privateProbe(void)
{
    RECT box;
    HDC queried;
    char row[126];
    if(!companion||!privateDC)return;
    SetWindowPos(companion,HWND_TOP,0,0,0,0,SWP_NOSIZE|SWP_NOMOVE|SWP_NOACTIVATE);
    queried=GetDC(companion);
    GetClipBox(privateDC,&box);
    wsprintf(row,"OWNDC p=%d same=%d clip=%d,%d..%d,%d cap=%d vis230=%d\r\n",
             phase,queried==privateDC,box.left,box.top,box.right,box.bottom,
             GetDeviceCaps(privateDC,HORZRES),PtVisible(privateDC,230,50)!=0);
    logLine(row);
    if(queried)ReleaseDC(companion,queried);
}
static void near reflowMax(void)
{
    HWND h, pending[32], active=GetActiveWindow(), foreground=GetFocus();
    int i,n=0,x=GetSystemMetrics(SM_CXFRAME),y=GetSystemMetrics(SM_CYFRAME);
    int width=GetSystemMetrics(SM_CXSCREEN)+2*x,height=GetSystemMetrics(SM_CYSCREEN)+2*y;
    char row[132];
    for(h=GetWindow(GetDesktopWindow(),GW_CHILD);h;h=GetWindow(h,GW_HWNDNEXT)){
        if(IsZoomed(h) && IsWindowVisible(h) && !IsIconic(h) && !GetWindow(h,GW_OWNER)){
            if(n>=32){logLine("AUTO REFUSED window limit\r\n");return;}
            pending[n++]=h;
        }
    }
    for(i=0;i<n;i++){
        RECT w,client;
        h=pending[i];
        if(!IsWindow(h)||!IsZoomed(h))continue;
        SetWindowPos(h,0,-x,-y,width,height,SWP_NOZORDER|SWP_NOACTIVATE);
        UpdateWindow(h);
        GetWindowRect(h,&w);GetClientRect(h,&client);
        wsprintf(row,"AUTO p=%d h=%u cookie=%d zoom=%d outer=%dx%d client=%dx%d\r\n",
                 phase,h,h==cookieApp,IsZoomed(h),w.right-w.left,w.bottom-w.top,
                 client.right,client.bottom);
        logLine(row);
    }
    wsprintf(row,"AUTO FOCUS p=%d windows=%d active=%d focus=%d\r\n",phase,n,
             active==GetActiveWindow(),foreground==GetFocus());
    logLine(row);
}
static int near rollbackGeometry(int want)
{
    RECT desk, a, b;
    char row[320];
    int bios=*(unsigned char FAR *)0x00400049L;
    int gdi=GetDeviceCaps(display,HORZRES);
    int user=GetSystemMetrics(SM_CXSCREEN);
    int apps=IsWindow(calc)&&IsWindow(clockwin)&&IsZoomed(cookieApp)&&IsZoomed(companion);
    BOOL ok;
    GetClientRect(GetDesktopWindow(),&desk);
    if(standalone){
        ok=bios==(want==640?10:9) && gdi==want && user==want && desk.right==want;
        wsprintf(row,"PANEL WIDTH expected=%d BIOS=%d GDI=%d USER=%d desk=%d ok=%d\r\n",
                 want,bios,gdi,user,desk.right,ok);
        logLine(row);
        return ok;
    }
    GetClientRect(cookieApp,&a);
    GetClientRect(companion,&b);
    ok=bios==(want==640?10:9) && gdi==want && user==want &&
        desk.right==want && a.right==want && b.right==want && apps;
    wsprintf(row,"LATE expect=%d BIOS=%d GDI=%d USER=%d desk=%d cookie=%d companion=%d apps=%d ok=%d\r\n",
        want,bios,gdi,user,desk.right,a.right,b.right,apps,ok);
    logLine(row);
    return ok;
}

static void near snapshot(void)
{
    RECT desk,clip,oldclip,cl;
    POINT a,b;
    HDC fresh,ic;
    char row[180];
    wsprintf(row,"Driver target=%u total inquiries=%u enables=%u disables=%u\r\n",
        probe(0),probe(1),probe(2),probe(3));logLine(row);
    traceInquiry(0);
    /* Each explicit typed inquiry below also increments the driver counter. */
    if(query((LPVOID)testInfo,1,NULL,NULL,NULL)){
        wsprintf(row,"Direct caller buffer=%ux%u\r\n",testInfo[4],testInfo[5]);logLine(row);
    }
    {
        unsigned mode=*((unsigned char FAR *)0x00400049L);
        unsigned width=(mode==8)?320:640;
        POINT mouse,old;
        GetCursorPos(&old);SetCursorPos(300,100);GetCursorPos(&mouse);SetCursorPos(old.x,old.y);
        wsprintf(row,"BIOS=%u mouseAfterX300=%d,%d VRAM reds=%u,%u greens=%u,%u\r\n",
          mode,mouse.x,mouse.y,
          vcolor(width,15,146),vcolor(width,15,147),vcolor(width,15,174),vcolor(width,15,175));logLine(row);
    }
    if(phase==2){
        RECT wide;
        POINT old,cleared,explicitClip;
        GetCursorPos(&old); ClipCursor(NULL);
        SetCursorPos(200,100); GetCursorPos(&cleared);
        SetRect(&wide,0,0,640,200); ClipCursor(&wide);
        SetCursorPos(200,100); GetCursorPos(&explicitClip);
        ClipCursor(NULL); SetCursorPos(old.x,old.y);
        wsprintf(row,"CURSOR requested=200 cleared=%d explicit=%d\r\n",cleared.x,explicitClip.x);
        logLine(row);
    }
    traceInquiry(1);
    fresh=GetDC(0);
    traceInquiry(2);
    ic=CreateIC("DISPLAY",NULL,NULL,NULL);
    traceInquiry(3);
    traceCaps(display,0);traceCaps(fresh,1);traceCaps(ic,2);traceUser();
    if(layoutReady && phase==3 && heldWide){
        checkHeldPixel(heldWide,320,20);
        checkHeldPixel(heldWide,300,21);
        {
            typedef int (FAR PASCAL *VISFN)(HDC,HRGN);
            VISFN selectVis=(VISFN)GetProcAddress(GetModuleHandle("GDI"),MAKEINTRESOURCE(105));
            HRGN narrow=CreateRectRgn(0,0,320,200);
            RECT box;
            int sel=0;
            if(selectVis && narrow){
                IntersectClipRect(heldWide,10,5,290,100);
                sel=0; /* Do not repair the held test DC again here. */
                GetClipBox(heldWide,&box);
                wsprintf(row,"HELDREFRESH select=%d clip=%d,%d..%d,%d visible300=%d\r\n",
                        sel,box.left,box.top,box.right,box.bottom,PtVisible(heldWide,300,21)!=0);
                logLine(row);
            }
            if(wideState){
                int ok=RestoreDC(heldWide,wideState);
                GetClipBox(heldWide,&box);
                wsprintf(row,"HELDRESTORE ok=%d clip=%d,%d..%d,%d visible300=%d\r\n",
                         ok,box.left,box.top,box.right,box.bottom,PtVisible(heldWide,300,21)!=0);
                logLine(row);
            }
            if(narrow)DeleteObject(narrow);
        }
        ReleaseDC(0,heldWide);
        heldWide=0;
    }
    if(layoutReady)reflowMax();
    if(phase!=1)privateProbe();
    if(phase==2){
        clipClassify();
        {
            HWND control=CreateWindow("ViewQaPanel","Max control",WS_OVERLAPPEDWINDOW,
                                    10,15,120,150,0,0,appInst,0);
            if(control){ShowWindow(control,SW_SHOWNORMAL);cycleMax(control);DestroyWindow(control);}
        }
        if(IsWindow(cookieApp)){
            RECT c;
            GetClientRect(cookieApp,&c);
            SendMessage(cookieApp,WM_LBUTTONDOWN,MK_LBUTTON,MAKELONG(c.right/2,58));
            cookieStatus(20);
            cookieStatus(21);

        }
    }
    if(lateRollback && phase==3)rollbackGeometry(320);
    if(phase==3 && IsWindow(cookieApp)){
        cookieStatus(30);
        {
            RECT restored;
            char row[100];
            ShowWindow(cookieApp,SW_RESTORE);
            GetWindowRect(cookieApp,&restored);
            wsprintf(row,"RESTORE same=%d normal=%d,%d..%d,%d\r\n",
                     EqualRect(&restored,&savedNormal),restored.left,restored.top,
                     restored.right,restored.bottom);
            logLine(row);
        }
    }
    GetWindowRect(GetDesktopWindow(),&desk);
    GetClientRect(GetDesktopWindow(),&cl);
    GetClipBox(display,&oldclip);
    GetClipBox(fresh,&clip);
    {
        HDC direct=CreateDC("DISPLAY",NULL,NULL,NULL);
        RECT visible;
        traceInquiry(4);
        if(direct){
            int kind=GetClipBox(direct,&visible);
            traceCaps(direct,3);
            wsprintf(row,"CREATEDC=%dx%d KIND=%d CLIP=%d,%d..%d,%d\r\n",
                GetDeviceCaps(direct,HORZRES),GetDeviceCaps(direct,VERTRES),kind,
                visible.left,visible.top,visible.right,visible.bottom);
            logLine(row);
            wsprintf(row,"VISIBLE x159=%u x200=%u\r\n",PtVisible(direct,159,100),PtVisible(direct,200,100));
            logLine(row);
            DeleteDC(direct);
        }else logLine("CREATEDC refused\r\n");
    }
    a.x=15;a.y=147;b.x=15;b.y=175;
    wsprintf(row,"p%d HELD=%dx%d FRESH=%dx%d IC=%dx%d USER=%dx%d\r\n",
        phase,GetDeviceCaps(display,HORZRES),GetDeviceCaps(display,VERTRES),
        fresh?GetDeviceCaps(fresh,HORZRES):0,fresh?GetDeviceCaps(fresh,VERTRES):0,
        ic?GetDeviceCaps(ic,HORZRES):0,ic?GetDeviceCaps(ic,VERTRES):0,
        GetSystemMetrics(SM_CXSCREEN),GetSystemMetrics(SM_CYSCREEN)); logLine(row);
    wsprintf(row,"DESK=%d,%d..%d,%d CLIENT=%dx%d CLIP=%dx%d HELDCLIP=%dx%d\r\n",
        desk.left,desk.top,desk.right,desk.bottom,cl.right,cl.bottom,
        clip.right,clip.bottom,oldclip.right,oldclip.bottom);logLine(row);
    wsprintf(row,"APPS=%u,%u tasks=%u,%u alive=%u,%u hits=%u,%u pixels=%u,%u\r\n",
        calc,clockwin,GetWindowTask(calc),GetWindowTask(clockwin),IsWindow(calc),IsWindow(clockwin),
        WindowFromPoint(a)==upper,WindowFromPoint(b)==lower,
        GetPixel(display,15,147)==RGB(255,0,0),GetPixel(display,15,175)==RGB(0,255,0));logLine(row);
    if(ic)DeleteDC(ic);
    if(fresh)ReleaseDC(0,fresh);
}

static int near printPreflight(unsigned expected)
{
    unsigned char FAR *bios=(unsigned char FAR *)0x00400049L;
    FARPROC g=GetProcAddress(GetModuleHandle("GDI"),"GETDEVICECAPS");
    FARPROC u=GetProcAddress(GetModuleHandle("USER"),MAKEINTRESOURCE(179));
    const unsigned char FAR *gcode=(const unsigned char FAR *)g;
    const unsigned char FAR *ucode=(const unsigned char FAR *)u;
    const unsigned char gi[]={0x8b,0x5e,0x08,0x0b,0xdb,0x74,0x16,0x8b,0x1f,0x8b,0x5f,0x32,
                              0x81,0x3f,0x00,0x03};
    const unsigned char ui[]={0x8e,0xc0,0x1f,0x58,0x26,0x8b,0x87,0x9a,0,0xcb};
    unsigned i;
    char row[122];
    BOOL ok=probe && display && !(GetWinFlags()&WF_PMODE);
    BOOL driverOK=FALSE;
    int biosmode=*bios;
    WORD userData=0;
    driverOK=ok && probe(19)==0x5632 && probe(20)==7 && probe(21)==0x0100 && probe(18)==expected;
    ok=ok && driverOK && g && u && LOWORD((DWORD)g)==0x3c74 &&
       LOWORD((DWORD)u)==0x1e14 && HIWORD((DWORD)g)==probe(11);
    for(i=0;ok && i<sizeof(gi);i++)ok=gcode[0x12+i]==gi[i];
    for(i=0;ok && i<sizeof(ui);i++)ok=ucode[0x15+i]==ui[i];
    ok=ok && probe(0)==expected && biosmode==(expected==320?9:10) &&
       GetSystemMetrics(SM_CXSCREEN)==(int)expected && GetSystemMetrics(SM_CYSCREEN)==200 &&
       GetDeviceCaps(display,HORZRES)==(int)expected && GetDeviceCaps(display,VERTRES)==200;
    if(ok && standalone){
        WORD actual=0;
        HGLOBAL lock=pinUser(&userData,&actual);
        ok=lock && actual==expected && userDefaults(userData,expected,expected,0);
        if(lock)GlobalUnlock(lock);
        if(!ok)logLine("LAYOUT PREFLIGHT REFUSED BEFORE SWITCH\r\n");
    }
    if(rejectTest)ok=FALSE;
    wsprintf(row,"PREFLIGHT expected=%u bios=%d driver=%d gdi=%d user=%d forced=%d accepted=%d\r\n",
              expected,biosmode,driverOK,GetDeviceCaps(display,HORZRES),
              GetSystemMetrics(SM_CXSCREEN),rejectTest,ok);
    logLine(row);
    return ok;
}
static BOOL FAR PASCAL markWindowForPaint(HWND h, LPARAM unused)
{
    HWND child;
    if(!IsWindowVisible(h))return TRUE;
    InvalidateRect(h,NULL,TRUE);
    for(child=GetWindow(h,GW_CHILD);child;child=GetWindow(child,GW_HWNDNEXT))
        markWindowForPaint(child,unused);
    return TRUE;
}

static int near keySwitch(int width)
{
    int old=reduced ? 640 : 320;
    char row[90];
    int pass;
    if(busy || old==width)return 0;
    if(standalone && (FindWindow("XTPan",NULL)||FindWindow("XYOverviewControl",NULL)||
                      FindWindow("CGAPan",NULL)||FindWindow("CGASlide",NULL))){
        MessageBox(upper,"Turn panning off before switching resolutions.","SL/2 Width",MB_OK|MB_ICONEXCLAMATION);
        return 0;
    }
    if(!printPreflight(old)){
        if(standalone)MessageBox(upper,"The current window layout could not be verified. The display was not changed.",
                                "SL/2 Width",MB_OK|MB_ICONEXCLAMATION);
        return 0;
    }
    busy=1;
    logLine("SWITCH begin: accepted preflight\r\n");
    phase=width==640 ? 2 : 3;
    disableOEM();
    if(probe(width)!=width){enableOEM();busy=0;return 0;}
    enableOEM();
    if(probe(18)!=width || *(volatile BYTE FAR *)0x00400049L!=(BYTE)(width==320?9:10)){
        disableOEM();probe(old);enableOEM();busy=0;return 0;
    }
    {
        WORD seg=0,have=0;HGLOBAL l=pinUser(&seg,&have);
        int safe=l&&have==old&&userDefaults(seg,old,old,0);
        if(l)GlobalUnlock(l);
        if(!safe){
            logLine("POST-OEM LAYOUT REFUSED; RESTORING WITHOUT CACHE WRITES\r\n");
            disableOEM();probe(old);enableOEM();busy=0;return 0;
        }
    }
    logLine("SWITCH OEM resumed\r\n");
    resizeUser(width);
    layoutReady=0;
    traceCaps(display,0);
    traceUser();
    logLine("SWITCH caches checked\r\n");
    if(layoutReady)reflowMax();
    reduced=width==640;
    if(standalone)refreshPanel();
    changes++;
    pass=layoutReady && rollbackGeometry(width);
    if(standalone && pass){
        FARPROC mark=MakeProcInstance((FARPROC)markWindowForPaint,appInst);
        HWND tstart=FindWindow("TandyStart",NULL);
        if(tstart)PostMessage(tstart,WM_WININICHANGE,0,0L);
        InvalidateRect(GetDesktopWindow(),NULL,TRUE);
        if(mark){EnumWindows((WNDENUMPROC)mark,0);FreeProcInstance(mark);}
    }
    wsprintf(row,"KEY SWITCH width=%d pass=%d changes=%d\r\n",width,pass,changes);
    logLine(row);
    if(IsWindow(cookieApp))cookieStatus(80+changes);
    busy=0;
    return pass;
}
static void near finish(void)
{
    if(keyMode && !keepWidth && (reduced ? 640 : 320)!=homeWidth){
        if(!keySwitch(homeWidth)){
            logLine("KEY CLOSE refused: could not restore starting geometry\r\n");
            if(keyQA)PostQuitMessage(1);
            return;
        }
    }else if(!keyMode && reduced){probe(320);disableOEM();enableOEM();resizeUser(320);}
    if(upper)KillTimer(upper,TEST_TIMER);
    logLine("COMPLETE=1\r\n");PostQuitMessage(0);
}
LONG FAR PASCAL panel(HWND h,UINT msg,WPARAM w,LPARAM l)
{
    switch(msg){
    case WM_PAINT:paintPanel(h);return 0;
    case WM_CLOSE:finish();return 0;
    case WM_COMMAND:
        if(standalone && h==upper && HIWORD(l)==BN_CLICKED){
            if(w==ID_WIDTH_SWITCH && (HWND)LOWORD(l)==switchButton){
                SetFocus(upper);
                keySwitch(reduced ? 320 : 640);
                return 0;
            }
            if(w==ID_WIDTH_CLOSE && (HWND)LOWORD(l)==closeButton){
                SetFocus(upper);
                finish();
                return 0;
            }
        }
        break;
    case WM_KEYDOWN:
        if(keyMode && h==upper && w==VK_F5){
            if(!(l & 0x40000000L))keySwitch(reduced ? 320 : 640);
            return 0;
        }
        if(keyMode && h==upper && w==VK_ESCAPE){finish();return 0;}
        break;
    case WM_TIMER:
        if(h==upper && w==2){
            HWND d=FindWindow(NULL,"About");
            if(d){RECT r;char t[96];GetWindowRect(d,&r);
                wsprintf(t,"COOKIEABOUT %d,%d..%d,%d\r\n",r.left,r.top,r.right,r.bottom);
                logLine(t);PostMessage(d,WM_COMMAND,IDCANCEL,0L);KillTimer(upper,2);}
            return 0;
        }
        if(h!=upper || w!=TEST_TIMER)return 0;
        if(keyQA){
            if(keyStep==0)
                logLine(changes==0 ? "KEY IDLE no automatic switch\r\n" :
                                    "KEY IDLE unexpected switch\r\n");
            if(keyStep<3)PostMessage(h,WM_KEYDOWN,VK_F5,0L);
            else PostMessage(h,WM_KEYDOWN,VK_ESCAPE,0L);
            keyStep++;
            return 0;
        }
        if(!phase && !printPreflight(320)){
            RECT r;
            char row[96];
            GetClientRect(GetDesktopWindow(),&r);
            wsprintf(row,"SAFE REFUSAL desktop=%d BIOS=%d swaps=%d\r\n",
                     r.right,*(unsigned char FAR *)0x00400049L,changes);
            logLine(row);
            finish();
            return 0;
        }
        logLine("Snapshot start\r\n");snapshot();
        if(phase==0){
            probe(640);reduced=1;changes++;
            logLine("New inquiry width=640, before OEM cycle\r\n");
        }else if(phase==1){
            logLine("Disabling and re-enabling OEM layer\r\n");
            disableOEM();enableOEM();resizeUser(640);
            if(rollbackTest){
                unsigned char FAR *bios=(unsigned char FAR *)0x00400049L;
                int mid=*bios;
                RECT r;
                char row[138];
                /* Do not install any of the 640-wide shared caches. */
                probe(320);disableOEM();enableOEM();resizeUser(320);
                reduced=0;
                GetClientRect(GetDesktopWindow(),&r);
                wsprintf(row,"ROLLBACK wide=%d restored=%d desktop=%d gdi=%d user=%d apps=%d,%d,%d\r\n",
                    mid,*bios,r.right,GetDeviceCaps(display,HORZRES),GetSystemMetrics(SM_CXSCREEN),
                    IsWindow(calc),IsWindow(clockwin),IsWindow(cookieApp));
                logLine(row);
                cookieStatus(77);
                finish();
                return 0;
            }
            InvalidateRect(upper,NULL,TRUE);InvalidateRect(lower,NULL,TRUE);
        }else if(phase==2){
            if(lateRollback){
                if(rollbackGeometry(640))logLine("FORCED FAILURE after shared state and app reflow\r\n");
                else logLine("INVALID late-rollback fixture\r\n");
                cookieStatus(78);
            }
            probe(320);disableOEM();enableOEM();resizeUser(320);reduced=0;changes++;
            InvalidateRect(upper,NULL,TRUE);InvalidateRect(lower,NULL,TRUE);
        }else finish();
        ++phase;return 0;
    }
    return DefWindowProc(h,msg,w,l);
}
int PASCAL WinMain(HINSTANCE ins,HINSTANCE prev,LPSTR cmd,int show)
{
    WNDCLASS wc;
    MSG m;
    HMODULE driver;
    UINT a,b;
    if(prev || (*cmd && lstrcmpi(cmd,"/TEST")&&lstrcmpi(cmd,"/DENY")&&lstrcmpi(cmd,"/BACK")&&lstrcmpi(cmd,"/LATE")&&
        lstrcmpi(cmd,"/KEY")&&lstrcmpi(cmd,"/KEYQA")&&lstrcmpi(cmd,"/PANEL")&&lstrcmpi(cmd,"/KEEP")))return 0;
    keepWidth=!lstrcmpi(cmd,"/KEEP");
    standalone=!*cmd || !lstrcmpi(cmd,"/PANEL") || keepWidth;
    keyQA=!lstrcmpi(cmd,"/KEYQA");
    keyMode=standalone || keyQA || !lstrcmpi(cmd,"/KEY");
    rollbackTest=!lstrcmpi(cmd,"/BACK");
    lateRollback=!lstrcmpi(cmd,"/LATE");
    rejectTest=!lstrcmpi(cmd,"/DENY");
    appInst=ins;
    if(*cmd){
        logFile=_lcreat("C:\\VIEWQA.LOG",0);
        if(logFile==HFILE_ERROR && !standalone)return 0;
    }
    logLine("Application entered\r\n");
    driver=GetModuleHandle("DISPLAY");
    if(!driver)driver=GetModuleHandle("LIVE");
    probe=(MET)GetProcAddress(driver,MAKEINTRESOURCE(510));
    if((FARPROC)probe!=GetProcAddress(driver,"T2ModeWidth"))return 0;
    query=(INQ)GetProcAddress(driver,MAKEINTRESOURCE(5));
    disableOEM=(CYCLE)GetProcAddress(GetModuleHandle("USER"),MAKEINTRESOURCE(4));
    enableOEM=(CYCLE)GetProcAddress(GetModuleHandle("USER"),MAKEINTRESOURCE(3));
    logLine("Driver exports resolved\r\n");
    if(!standalone||!probe||probe(19)!=0x5632||probe(20)!=7||probe(21)!=0x0100)return 0;
    if(standalone && GetSystemMetrics(SM_CXSCREEN)==640)homeWidth=640;
    reduced=homeWidth==640;
    if(!probe || !query || !enableOEM || !disableOEM ||
       GetSystemMetrics(SM_CXSCREEN)!=homeWidth||GetSystemMetrics(SM_CYSCREEN)!=200){
        logLine("Refused: expected freshly rebuilt native 320x200 driver\r\n");
        if(logFile!=HFILE_ERROR)_lclose(logFile);
        if(standalone)MessageBox(NULL,
          "Live switching needs the matching Tandy driver and a 320 or 640 x 200 start. The display was not changed.",
          "SL/2 Width",MB_OK|MB_ICONEXCLAMATION);
        else ExitWindows(0,0);
        return 0;
    }
    if(!standalone){
    logLine("Starting Calculator\r\n");
    a=WinExec("CALC.EXE",SW_SHOWNORMAL);
    logLine("Starting Clock\r\n");
    b=WinExec("CLOCK.EXE",SW_SHOWNORMAL);
    logLine("Finding both windows\r\n");
    calc=findNew(a,"Calculator");clockwin=findNew(b,"Clock");
    {
        int i; UINT started=WinExec("C:\\COOKIE.EXE",SW_SHOWMAXIMIZED);
        cookieApp=findNew(started,"Cookie");
        if(IsWindow(cookieApp)){
            for(i=0;i<12;i++)SendMessage(cookieApp,WM_KEYDOWN,VK_SPACE,0L);
            SendMessage(cookieApp,WM_COMMAND,20,0L);
            cookieStatus(0);
            ShowWindow(cookieApp,SW_RESTORE);
            GetWindowRect(cookieApp,&savedNormal);
            ShowWindow(cookieApp,SW_SHOWMAXIMIZED);
        } else logLine("COOKIE launch failed\r\n");
    }
    }
    display=GetDC(0);
    wc.style=0;wc.lpfnWndProc=panel;wc.cbClsExtra=0;wc.cbWndExtra=0;
    wc.hInstance=ins;wc.hIcon=0;wc.hCursor=LoadCursor(0,IDC_ARROW);
    wc.hbrBackground=0;wc.lpszMenuName=0;wc.lpszClassName="ViewQaPanel";
    if(!display||!RegisterClass(&wc))goto done;
    if(!standalone){
    wc.style=CS_OWNDC;
    wc.lpszClassName="ViewQaPrivate";
    if(!RegisterClass(&wc))goto done;
    companion=CreateWindow("ViewQaPrivate","Companion",WS_OVERLAPPEDWINDOW,
              10,20,120,145,0,0,ins,0);
    if(companion){
        ShowWindow(companion,SW_SHOWMAXIMIZED);
        privateDC=GetDC(companion);
        if(privateDC){
            HRGN app=CreateRectRgn(9,7,300,110);
            if(app){
                SelectClipRgn(privateDC,app);
                DeleteObject(app);
            }
        }
    }
    }
    upper=CreateWindow("ViewQaPanel",standalone ? "SL/2 Width" : "Upper",
              WS_POPUP|WS_VISIBLE|(standalone ? WS_CLIPCHILDREN|WS_CAPTION|WS_SYSMENU : 0L),
              8,136,standalone ? 144 : (keyMode ? 142 : 80),standalone ? 55 : 18,0,0,ins,0);
    if(standalone && upper){
        widthLabel=CreateWindow("STATIC","",WS_CHILD|WS_VISIBLE|SS_LEFT,
                    5,4,131,16,upper,(HMENU)ID_WIDTH_LABEL,ins,0);
        switchButton=CreateWindow("BUTTON","",WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,
                      5,21,81,16,upper,(HMENU)ID_WIDTH_SWITCH,ins,0);
        closeButton=CreateWindow("BUTTON",keepWidth ? "Done" : "Esc",WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,
                     92,21,43,16,upper,(HMENU)ID_WIDTH_CLOSE,ins,0);
        if(!widthLabel || !switchButton || !closeButton)goto done;
        refreshPanel();
    }
    if(!standalone)lower=CreateWindow("ViewQaPanel","Lower",WS_POPUP|WS_VISIBLE,
              8,170,80,18,0,0,ins,0);
    if(!upper||(!standalone&&!lower)||((!keyMode || keyQA)&&!SetTimer(upper,TEST_TIMER,2200,0)))goto done;
    if(keyMode){SetActiveWindow(upper);SetFocus(upper);}
    logLine("Entering event loop\r\n");
    UpdateWindow(upper);if(lower)UpdateWindow(lower);
    while(GetMessage(&m,0,0,0)){
        if(standalone && (m.hwnd==switchButton || m.hwnd==closeButton) &&
           m.message==WM_KEYDOWN && (m.wParam==VK_F5 || m.wParam==VK_ESCAPE)){
            SendMessage(upper,m.message,m.wParam,m.lParam);
            continue;
        }
        TranslateMessage(&m);DispatchMessage(&m);
    }
done:
    if(!changes)logLine("NO TRANSITION\r\n");
    if(heldWide)ReleaseDC(0,heldWide);
    if(display)ReleaseDC(0,display);
    if(privateDC)ReleaseDC(companion,privateDC);
    if(companion)DestroyWindow(companion);
    if(lower)DestroyWindow(lower);
    if(upper)DestroyWindow(upper);
    if(logFile!=HFILE_ERROR)_lclose(logFile);
    if(!standalone)ExitWindows(0,0);
    return 0;
}
