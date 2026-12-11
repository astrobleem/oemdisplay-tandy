/* Stock Win3.0 /R bounded PC1 shared geometry reader.
 * Layout signatures are from the previously qualified stock USER/GDI
 * observation, which compared these same cache locations to public calls.
 * No descriptor, cursor clip, screen region or desktop-state writes here.
 */
#define WINVER 0x0300
#include <windows.h>
#include <string.h>
typedef WORD (FAR PASCAL *ReadPlacement)(HWND,LPRECT,LPPOINT);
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

typedef struct {HGLOBAL gd,us;WORD FAR *caps;WORD FAR *ud;HRGN screen;WORD fx,fy,gap;} LOCKMAP;
static int gdiCache(HDC h,int w,int ht,LOCKMAP *keep){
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
            if(table && table<=0xffc0 && (DWORD)table+64U<=n){
                p=(const WORD FAR *)MAKELONG(table,segment);
                ok=p[0]==0x0300&&p[1]==DT_RASDISPLAY&&p[2]==GetDeviceCaps(h,HORZSIZE)&&
                   p[3]==GetDeviceCaps(h,VERTSIZE)&&p[4]==w&&p[5]==ht&&
                   p[26]==w&&(int)p[27]==-ht&&p[30]==w&&(int)p[31]==-ht&&
                   GetDeviceCaps(h,HORZRES)==w&&GetDeviceCaps(h,VERTRES)==ht;
                if(ok){
                    observe("CAP_MM_X",p[2]);observe("CAP_MM_Y",p[3]);
                    observe("CAP_METRIC_X",p[26]);observe("CAP_METRIC_Y",(int)p[27]);
                    if(keep){keep->gd=block;keep->caps=(WORD FAR*)p;block=0;}
                }
            }
        }
    }
    if(block)GlobalUnlock(block);
done:
    GlobalUnlock(s.h);
    return ok;
}

static int userCache(int w,int h,LOCKMAP *keep){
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
    FindWindow(0,"__PC1_nonexistent_slot__");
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
       p[0x00bc/2]>=h||h-p[0x00bc/2]>32||
       p[0x0a10/2]!=w||p[0x0a1a/2]!=h||
       p[0x0826/2]!=w+2*fx||p[0x0828/2]!=h+2*fy||p[0x0832/2]!=w+2*fx||p[0x0834/2]!=h+2*fy||
       p[0x083a/2]||p[0x083c/2]||p[0x083e/2]!=w||p[0x0840/2]!=h)goto freeblock;
    why=9;
    if(GetRgnBox((HRGN)p[0x061a/2],&box)==SIMPLEREGION&&dims(&box,w,h)){
        ok=1;
        if(keep){
            keep->us=block;keep->ud=(WORD FAR*)p;keep->screen=(HRGN)p[0x061a/2];
            keep->fx=fx;keep->fy=fy;keep->gap=h-p[0x00bc/2];block=0;
        }
    }
freeblock:
    if(block)GlobalUnlock(block);
done:
    if(mc)GlobalUnlock(cm.h);
    if(ic)GlobalUnlock(ci.h);
    GlobalUnlock(cu.h);
    if(!ok)observe("USER_FAIL",why);
    return ok;
}

/* Observe the real SYSTEM_FONT. The fullscreen delta comes from native
 * USER metrics, never from a guessed caption size or font name alone. */
static int font(HDC dc,int h){
    HFONT sys=(HFONT)GetStockObject(SYSTEM_FONT),previous;
    TEXTMETRIC tm;
    char face[32];
    int ok;
    if(!sys)return 0;
    previous=SelectObject(dc,sys);
    if(!previous)return 0;
    ok=GetTextFace(dc,sizeof(face),face)>0&&!lstrcmpi(face,"SYSTEM")&&GetTextMetrics(dc,&tm);
    if(ok){
        observe("SYSTEM_HEIGHT",tm.tmHeight);
        observe("SYSTEM_ASCENT",tm.tmAscent);
        observe("SYSTEM_LEADING",tm.tmExternalLeading);
        observe("SYSTEM_FULLSCREEN_DELTA",h-GetSystemMetrics(SM_CYFULLSCREEN));
    }
    SelectObject(dc,previous);
    return ok;
}
