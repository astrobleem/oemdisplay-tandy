/* PCjr original Win 3.0 real-mode layout admission, reads only.
 * Layout signatures are from the previously qualified stock USER/GDI
 * observation, which compared these same cache locations to public calls.
 * No descriptor, cursor clip, screen region or desktop-state writes here.
 */
#define WINVER 0x0300
#include <windows.h>
#include <string.h>
typedef WORD (FAR PASCAL *ReadPlacement)(HWND,LPRECT,LPPOINT);
typedef WORD (FAR PASCAL *Ready)(void);
typedef WORD (FAR PASCAL *Trial)(WORD);
static HFILE logf;
static int good=1;
static HINSTANCE instance;
static void line(char *k,int v){
    char b[70];int n=wsprintf(b,"%s=%d\r\n",(LPSTR)k,v);
    _lwrite(logf,b,n);
}
static void observe(char *k,int v){
    char b[77];int n=wsprintf(b,"OBS %s=%d\r\n",(LPSTR)k,v);
    _lwrite(logf,b,n);
}
static void observeRect(char *k,const RECT *r){
    char b[95];int n=wsprintf(b,"OBS %s=%d,%d,%d,%d\r\n",(LPSTR)k,r->left,r->top,r->right,r->bottom);
    _lwrite(logf,b,n);
}
static void need(char *k,int v){line(k,v);if(!v)good=0;}
static int dims(const RECT *r,int w,int h){return r->left==0&&r->top==0&&r->right==w&&r->bottom==h;}
static int fits(const RECT *r,int w,int h){
    return r->left>=0&&r->top>=0&&r->right>r->left&&r->bottom>r->top&&r->right<=w&&r->bottom<=h;
}
static int eq(const unsigned char FAR *p,const unsigned char *q,unsigned n){
    unsigned i;
    for(i=0;i<n;i++)if(p[i]!=q[i])return 0;
    return 1;
}
static const BYTE FAR *codeLock(FARPROC f,WORD required,SEGINFO *info){
    const BYTE FAR *p;
    info->h=0;info->cbSegment=0;
    if(!f)return 0;
    GetCodeInfo(f,info);
    if(!info->h || info->cbSegment<required)return 0;
    p=GlobalLock(info->h);
    if(!p)return 0;
    if(LOWORD((DWORD)p)||HIWORD((DWORD)p)!=HIWORD((DWORD)f)){
        GlobalUnlock(info->h);
        return 0;
    }
    return p;
}

/* A discardable exported entry can be a thunk. GetCodeInfo binds its
 * exact segment handle; compare that handle and length again while locked,
 * and compare the proved code bytes before consuming any data offsets. */
static const BYTE FAR *codePage(FARPROC f,WORD size,SEGINFO *info){
    SEGINFO check;
    const BYTE FAR *p;
    info->h=0;info->cbSegment=0;
    if(!f)return 0;
    GetCodeInfo(f,info);
    if(!info->h||info->cbSegment!=size)return 0;
    p=GlobalLock(info->h);
    if(!p)return 0;
    GetCodeInfo(f,&check);
    if(LOWORD((DWORD)p)||!HIWORD((DWORD)p)||check.h!=info->h||check.cbSegment!=size){
        GlobalUnlock(info->h);
        return 0;
    }
    return p;
}

static const WORD FAR *dataLock(WORD segment,HGLOBAL *handle,DWORD *bytes){
    DWORD mapped;
    const WORD FAR *p;
    if(segment<0x50||segment>=0xa000)return 0;
    mapped=GlobalHandle(segment);
    if(HIWORD(mapped)!=segment||!LOWORD(mapped))return 0;
    *handle=(HGLOBAL)LOWORD(mapped);
    *bytes=GlobalSize(*handle);
    p=(const WORD FAR *)GlobalLock(*handle);
    if(p && (LOWORD((DWORD)p)||HIWORD((DWORD)p)!=segment)){
        GlobalUnlock(*handle);
        p=0;
    }
    return p;
}

static int gdiCache(HDC h,int w,int ht){
    static const BYTE sig[]={0x8b,0x5e,0x08,0x0b,0xdb,0x74,0x16,0x8b,0x1f,0x8b,0x5f,0x32,0x81,0x3f,0x00,0x03};
    FARPROC f=GetProcAddress(GetModuleHandle("GDI"),"GETDEVICECAPS");
    SEGINFO s;
    const BYTE FAR *c;
    const WORD FAR *p;
    HGLOBAL block;
    DWORD n;
    WORD segment,d=(WORD)h,obj,table;
    int ok=0;
    if(!f||LOWORD((DWORD)f)!=0x3c74)return 0;
    c=codeLock(f,0x3c9a,&s);
    if(!c)return 0;
    c+=0x3c74;
    if(c[0]!=0xb8||c[7]!=0x1e||c[8]!=0x8e||c[9]!=0xd8||!eq(c+0x12,sig,sizeof(sig)))goto done;
    segment=c[1]+((WORD)c[2]<<8);
    p=dataLock(segment,&block,&n);
    if(!p)goto done;
    if(d && (DWORD)d+2U<=n){
        obj=* (const WORD FAR *)MAKELONG(d,segment);
        if(obj && obj<=0xffcc && (DWORD)obj+0x34U<=n){
            table=*(const WORD FAR *)MAKELONG(obj+0x32,segment);
            if(table && table<=0xfff4 && (DWORD)table+12U<=n){
                p=(const WORD FAR *)MAKELONG(table,segment);
                ok=p[0]==0x0300&&p[4]==w&&p[5]==ht&&GetDeviceCaps(h,HORZRES)==w&&GetDeviceCaps(h,VERTRES)==ht;
            }
        }
    }
    GlobalUnlock(block);
done:
    GlobalUnlock(s.h);
    return ok;
}

static int userCache(int w,int h){
    static const BYTE signature[]={0x8e,0xc0,0x1f,0x58,0x26,0x8b,0x87,0x9a,0,0xcb};
    static const BYTE init[]={0xa1,0x7a,0x0b,0xd1,0xe0,0x03,0x06,0x10,0x0a,0xa3,0x26,0x08,
        0xa1,0x82,0x0b,0xd1,0xe0,0x03,0x06,0x1a,0x0a,0xa3,0x28,0x08};
    static const BYTE copy[]={0xa1,0x26,0x08,0x8b,0x16,0x28,0x08,0xa3,0xa8,0x07};
    static const BYTE track[]={0xa1,0x32,0x08,0x8b,0x16,0x34,0x08,0xa3,0xb4,0x07};
    static const BYTE regionpath[]={0x8b,0x3e,0xfc,0x07,0x8b,0x5e,0x08,0x8b,0x77,0x02,0x0b,0xf6,0x75,0x07,
        0x8b,0x3e,0x1a,0x06,0xe9,0x5b,0x01};
    static const BYTE clpath[]={0x75,0x05,0xb9,0x3a,0x08,0x1e,0x07};
    HMODULE user=GetModuleHandle("USER");
    FARPROC f=GetProcAddress(user,MAKEINTRESOURCE(179));
    FARPROC a=GetProcAddress(user,MAKEINTRESOURCE(168));
    FARPROC b=GetProcAddress(user,MAKEINTRESOURCE(56));
    FARPROC clip=GetProcAddress(user,MAKEINTRESOURCE(16));
    SEGINFO cu,ci,cm;
    const BYTE FAR *u;
    const BYTE FAR *ic=0;
    const BYTE FAR *mc=0;
    const WORD FAR *p;
    HGLOBAL block;
    DWORD n;
    WORD segment=0,reported=0,fx,fy,first,second;
    RECT box;
    int ok=0,why=1;
    if(!f||!clip||LOWORD((DWORD)f)!=0x1e14||LOWORD((DWORD)clip)!=0x4d0c||
         HIWORD((DWORD)f)!=HIWORD((DWORD)clip)){observe("USER_FAIL",why);return 0;}
    u=codeLock(f,0x4d27,&cu);
    if(!u){observe("USER_FAIL",2);return 0;}
    why=3;
    if(!eq(u+0x1e29,signature,sizeof(signature))||!eq(u+0x16a4,regionpath,sizeof(regionpath))||
       !eq(u+0x4d18,clpath,sizeof(clpath)))goto done;
    why=4;
    /* FindWindow is a getter in the same stock segment as MoveWindow. */
    FindWindow(0,"__PCjr_nonexistent_slot__");
    a=GetProcAddress(user,MAKEINTRESOURCE(168));
    b=GetProcAddress(user,MAKEINTRESOURCE(56));
    ic=codePage(a,0x2234,&ci);
    mc=codePage(b,0x1e9e,&cm);
    if(!ic||!mc){observe("USER_INIT_PAGE",ic!=0);observe("USER_MOVE_PAGE",mc!=0);}
    if(!ic||!mc||ci.cbSegment!=0x2234||cm.cbSegment!=0x1e9e||!eq(ic+0x1fdf,init,sizeof(init))||
       !eq(mc+0x1998,copy,sizeof(copy))||!eq(mc+0x1a04,track,sizeof(track)))goto done;
    why=5;
    _asm {
        xor ax,ax
        push ax
        call dword ptr f
        mov reported,ax
        mov segment,es
    }
    p=dataLock(segment,&block,&n);
    if(!p)goto done;
    why=6;
    if(n<0x0a1c)goto freeblock;
    /* Pinned data must still be the current stock USER metrics segment. */
    _asm {
        xor ax,ax
        push ax
        call dword ptr f
        mov first,ax
        mov second,es
    }
    why=7;
    if(first!=reported||second!=segment||reported!=w)goto freeblock;
    fx=GetSystemMetrics(SM_CXFRAME);
    fy=GetSystemMetrics(SM_CYFRAME);
    why=8;
    if(GetSystemMetrics(SM_CXSCREEN)==w&&GetSystemMetrics(SM_CYSCREEN)==h){
        observe("USER_RAW_X",p[0x009a/2]);observe("USER_RAW_Y",p[0x009c/2]);
        observe("USER_FULL_X",p[0x00ba/2]);observe("USER_FULL_Y",p[0x00bc/2]);
        observe("USER_PUBLIC_FULL_X",GetSystemMetrics(SM_CXFULLSCREEN));
        observe("USER_PUBLIC_FULL_Y",GetSystemMetrics(SM_CYFULLSCREEN));
        observe("USER_DIM_X",p[0x0a10/2]);observe("USER_DIM_Y",p[0x0a1a/2]);
        observe("USER_MAX_X",p[0x0826/2]);observe("USER_MAX_Y",p[0x0828/2]);
        observe("USER_TRACK_X",p[0x0832/2]);observe("USER_TRACK_Y",p[0x0834/2]);
        observe("USER_FX",fx);observe("USER_FY",fy);
        observe("USER_CLIP_R",p[0x083e/2]);observe("USER_CLIP_B",p[0x0840/2]);
    }
    if(GetSystemMetrics(SM_CXSCREEN)!=w||GetSystemMetrics(SM_CYSCREEN)!=h||
       p[0x009a/2]!=w||p[0x009c/2]!=h||
       p[0x00ba/2]!=GetSystemMetrics(SM_CXFULLSCREEN)||p[0x00bc/2]!=GetSystemMetrics(SM_CYFULLSCREEN)||
       p[0x0a10/2]!=w||p[0x0a1a/2]!=h||
       p[0x0826/2]!=w+2*fx||p[0x0828/2]!=h+2*fy||p[0x0832/2]!=w+2*fx||p[0x0834/2]!=h+2*fy||
       p[0x083a/2]||p[0x083c/2]||p[0x083e/2]!=w||p[0x0840/2]!=h)goto freeblock;
    why=9;
    if(GetRgnBox((HRGN)p[0x061a/2],&box)==SIMPLEREGION&&dims(&box,w,h))ok=1;
freeblock:
    GlobalUnlock(block);
done:
    if(mc)GlobalUnlock(cm.h);
    if(ic)GlobalUnlock(ci.h);
    GlobalUnlock(cu.h);
    if(!ok)observe("USER_FAIL",why);
    return ok;
}

long FAR PASCAL TestWnd(HWND h,UINT m,WPARAM w,LPARAM l){return DefWindowProc(h,m,w,l);}
static HWND make(int x,int y,int w,int h){
    return CreateWindow("ApertureAdmission","Admission window",WS_OVERLAPPEDWINDOW,
                        x,y,w,h,0,0,instance,0);
}
static int pan(HDC dc,int x,int y,int w,int h){
    int q[2],r[6];
    q[0]=x;q[1]=y;
    return Escape(dc,0x5860,sizeof(q),(LPSTR)q,(LPSTR)r)>0&&
       r[0]==x&&r[1]==y&&r[2]==320&&r[3]==200&&r[4]==w&&r[5]==h;
}
static HWND findPM(void){
    HWND w=FindWindow("Progman",0);
    if(!w)w=FindWindow(0,"Program Manager");
    return w;
}
static HWND waitPM(void){
    int i=0,n;
    MSG msg;
    HWND w=findPM();
    if(w&&IsWindowVisible(w))return w;
    n=SetTimer(0,0,100,0);
    if(!n)return 0;
    /* WIN.INI run can execute before Progman has shown its main window.
       Yield through actual Windows messages, not a CPU spin. */
    while(i<30 && GetMessage(&msg,0,0,0)){
        if(msg.message==WM_TIMER && msg.wParam==n)++i;
        else DispatchMessage(&msg);
        w=findPM();
        if(w&&IsWindowVisible(w))break;
    }
    KillTimer(0,n);
    if(!w || !IsWindowVisible(w)){
        char cls[64],txt[64],out[164];
        for(w=GetWindow(GetDesktopWindow(),GW_CHILD),i=0;w&&i<24;w=GetWindow(w,GW_HWNDNEXT),i++){
            GetClassName(w,cls,sizeof(cls));GetWindowText(w,txt,sizeof(txt));
            _lwrite(logf,out,wsprintf(out,"OBS TOP class=%s title=%s visible=%d\r\n",
                (LPSTR)cls,(LPSTR)txt,IsWindowVisible(w)!=0));
        }
        w=0;
    }
    return w;
}
int PASCAL WinMain(HINSTANCE h,HINSTANCE old,LPSTR cmd,int show){
    int w,ht,views,wrong,pageFault,transaction;
    Trial trial;
    Ready ready;
    BYTE originalPage;
    HWND pm;
    RECT desk,box,normal,hiddenBox;
    HDC dc;
    HWND inside,outside;
    FARPROC named,ordinal;
    ReadPlacement r;
    WNDCLASS cls;
    instance=h;
    if(old||GetWinFlags()&WF_PMODE)return 1;
    w=GetPrivateProfileInt("Test","Width",0,"C:\\JRLAY.INI");ht=GetPrivateProfileInt("Test","Height",0,"C:\\JRLAY.INI");
    logf=_lcreat("C:\\JRLAY.LOG",0);
    if(logf==HFILE_ERROR)return 2;
    if(!((w==320&&ht==200)||(w==640&&ht==400))){line("PASS",0);goto quit;}
    line("WIDTH",w);line("HEIGHT",ht);
    pageFault=GetPrivateProfileInt("Test","WrongPage",0,"C:\\JRLAY.INI");
    transaction=GetPrivateProfileInt("Test","Trial",0,"C:\\JRLAY.INI");
    pm=waitPM();
    need("ACTIVE_PROGMAN",pm && IsWindow(pm) && IsWindowVisible(pm));
    need("BIOS_CONVENTIONAL_640",*(WORD FAR *)0x00400013UL==640);
    need("NATIVE_MODE_09",*(BYTE FAR *)0x00400049UL==9);
    originalPage=*(BYTE FAR *)0x0040008aUL;
    need("ORIGINAL_CPU_CRT_PAGE",(originalPage&0x3f)==0x36);
    wrong=(ht==200?400:200);
    dc=GetDC(0);
    if(!dc){line("PASS",0);goto quit;}
    GetClientRect(GetDesktopWindow(),&desk);GetClipBox(dc,&box);
    need("DESKTOP",dims(&desk,w,ht)&&dims(&box,w,ht));
    need("GDI",gdiCache(dc,w,ht));
    need("GDI_WRONG_HEIGHT_REFUSED",!gdiCache(dc,w,wrong));
    need("USER",userCache(w,ht));
    need("USER_WRONG_HEIGHT_REFUSED",!userCache(w,wrong));
    views=w==640;
    ready=(Ready)GetProcAddress(GetModuleHandle("DISPLAY"),MAKEINTRESOURCE(514));
    need("MATCHING_READINESS",views?(ready && ready()==0x1800):!ready);
    if(views){
        if(transaction){
            ShowCursor(FALSE);
            need("PREPARE_ORIGIN_MARKERS",PatBlt(dc,16,16,2,1,WHITENESS) &&
                 PatBlt(dc,176,116,2,1,BLACKNESS));
        }
        need("PAN_NONZERO",pan(dc,160,100,w,ht));
        need("NONZERO_GDI",gdiCache(dc,w,ht));
        need("NONZERO_USER",userCache(w,ht));
        if(transaction){
            const BYTE FAR *sentinel=(const BYTE FAR *)0x18000288UL;
            int req[2],orig[6];
            trial=(Trial)GetProcAddress(GetModuleHandle("DISPLAY"),MAKEINTRESOURCE(515));
            need("MATCHED_TRIAL",trial && ready && ready()==0x1800);
            req[0]=-1;req[1]=0;
            need("INVALID_OP_REFUSED",trial && trial(99)==0);
            need("FORCED_DESCRIPTOR_REFUSAL",trial && trial(2)==2 && *sentinel==0);
            need("FIXED_VIEW_AND_RESTORED",trial && trial(1)==1 && *sentinel==0);
            need("OLD_ORIGIN_RESTORED",Escape(dc,0x5860,4,(LPSTR)req,(LPSTR)orig)>0 &&
                 orig[0]==160 && orig[1]==100 && orig[4]==640 && orig[5]==400);
            need("HELD_CLIP_UNCHANGED",GetClipBox(dc,&box)!=ERROR && dims(&box,640,400));
            need("HELD_GDI_UNCHANGED",gdiCache(dc,640,400));
            need("USER_LAYOUT_UNCHANGED",userCache(640,400));
            ShowCursor(TRUE);
        }
        if(pageFault){
            int req[2],result[6];
            const BYTE FAR *sentinel=(const BYTE FAR *)0x180000a0UL;
            BYTE oldPixel=*sentinel;
            req[0]=req[1]=0;
            need("WRONG_CPU_PAGE_REFUSED",ready && ready()==0);
            need("WRONG_PAGE_MOVE_REFUSED",Escape(dc,0x5860,4,(LPSTR)req,(LPSTR)result)==0);
            req[0]=-1;
            need("UNCHANGED_ORIGIN",Escape(dc,0x5860,4,(LPSTR)req,(LPSTR)result)>0&&result[0]==160&&result[1]==100);
            need("BDA_RESTORED",*(BYTE FAR *)0x0040008aUL==originalPage);
            need("PAGE_BYTES_UNCHANGED",*sentinel==oldPixel);
        }else need("PAN_HOME",pan(dc,0,0,w,ht));
    }
    ReleaseDC(0,dc);
    memset(&cls,0,sizeof(cls));cls.lpfnWndProc=TestWnd;cls.hInstance=h;cls.lpszClassName="ApertureAdmission";
    if(!RegisterClass(&cls)){line("PASS",0);goto quit;}
    inside=make(35,40,120,65);outside=make(130,160,140,75);
    if(!inside||!outside){line("PASS",0);goto quit;}
    ShowWindow(inside,SW_SHOW);ShowWindow(outside,SW_SHOW);
    GetWindowRect(inside,&normal);
    need("NORMAL_FITS",normal.left==35&&normal.top==40&&fits(&normal,320,200));
    GetWindowRect(outside,&normal);
    observeRect("HEIGHT_ONLY_RECT",&normal);
    need("HEIGHT_ALONE_REFUSED",normal.left>=0&&normal.right<=320&&normal.top==160&&normal.bottom>200&&!fits(&normal,320,200));
    named=GetProcAddress(GetModuleHandle("USER"),"GETINTERNALWINDOWPOS");
    ordinal=GetProcAddress(GetModuleHandle("USER"),MAKEINTRESOURCE(460));
    need("PLACE_IDENTITY",named&&named==ordinal);
    if(named&&named==ordinal){
        r=(ReadPlacement)named;
        ShowWindow(outside,SW_SHOWMAXIMIZED);ShowWindow(outside,SW_HIDE);
        need("HIDDEN_MAXIMIZED",!IsWindowVisible(outside)&&IsZoomed(outside));
        need("HIDDEN_RESTORE_REFUSED",r(outside,&hiddenBox,0)==SW_SHOWMAXIMIZED&&
           EqualRect(&hiddenBox,&normal)&&!fits(&hiddenBox,320,200));
        ShowWindow(outside,SW_SHOWNORMAL);
        SetWindowPos(outside,0,130,110,140,75,SWP_NOACTIVATE|SWP_NOZORDER);
        GetWindowRect(outside,&normal);
        ShowWindow(outside,SW_SHOWMAXIMIZED);ShowWindow(outside,SW_HIDE);
        wrong=r(outside,&hiddenBox,0);
        observeRect("HIDDEN_TEST_NORMAL",&normal);observeRect("HIDDEN_TEST_SAVED",&hiddenBox);
        need("HIDDEN_SAFE_ACCEPTED",wrong==SW_SHOWMAXIMIZED&&
           EqualRect(&hiddenBox,&normal)&&fits(&hiddenBox,320,200));
        /* Model a last-minute hidden restore change after initial admission:
           move through USER, then resolve the placement again, never write a cache. */
        ShowWindow(outside,SW_SHOWNORMAL);
        SetWindowPos(outside,0,130,161,140,75,SWP_NOACTIVATE|SWP_NOZORDER);
        GetWindowRect(outside,&normal);
        ShowWindow(outside,SW_SHOWMAXIMIZED);ShowWindow(outside,SW_HIDE);
        need("LATE_PLACEMENT_REFUSED",r(outside,&hiddenBox,0)==SW_SHOWMAXIMIZED&&
           EqualRect(&hiddenBox,&normal)&&hiddenBox.bottom>200&&!fits(&hiddenBox,320,200));
    }
    DestroyWindow(outside);DestroyWindow(inside);
    need("PROGMAN_UNCHANGED",pm&&pm==findPM()&&IsWindowVisible(pm));
    line("PASS",good);
quit:
    _lclose(logf);
    ExitWindows(0,0);
    return 0;
}
