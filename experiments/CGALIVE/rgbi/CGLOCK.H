/* Stock Win3.0 /R CGA two-axis admission, reads only.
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
            if(table && table<=0xfff4 && (DWORD)table+12U<=n){
                p=(const WORD FAR *)MAKELONG(table,segment);
                ok=p[0]==0x0300&&p[2]==(WORD)(w*3/2)&&p[3]==(WORD)(ht*9/5)&&p[4]==(WORD)w&&p[5]==(WORD)ht&&GetDeviceCaps(h,HORZRES)==w&&GetDeviceCaps(h,VERTRES)==ht;
                if(ok&&keep){keep->gd=block;keep->caps=(WORD FAR*)p;block=0;}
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
    FindWindow(0,"__CGA_nonexistent_slot__");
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
    if(n<0x0a1cUL)goto freeblock;
    /* Pinned data must still be the current stock USER metrics segment. */
    _asm {
        xor ax,ax
        push ax
        call dword ptr f
        mov first,ax
        mov second,es
    }
    why=7;
    if(first!=reported||second!=segment||reported!=(WORD)w)goto freeblock;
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
    /* Both UI6 cold profiles reported an eight-row title area.
     * Never reuse the sixteen-row delta of the stock CGASYS fixture. */
    if(GetSystemMetrics(SM_CXSCREEN)!=w||GetSystemMetrics(SM_CYSCREEN)!=h||
       p[0x009a/2]!=(WORD)(w)||p[0x009c/2]!=(WORD)(h)||
       p[0x00ba/2]!=(WORD)(GetSystemMetrics(SM_CXFULLSCREEN))||p[0x00bc/2]!=(WORD)(GetSystemMetrics(SM_CYFULLSCREEN))||
       p[0x00ba/2]!=(WORD)(w)||p[0x00bc/2]!=(WORD)(h-8)||
       p[0x0a10/2]!=(WORD)(w)||p[0x0a1a/2]!=(WORD)(h)||
       p[0x0826/2]!=(WORD)(w+2*fx)||p[0x0828/2]!=(WORD)(h+2*fy)||p[0x0832/2]!=(WORD)(w+2*fx)||p[0x0834/2]!=(WORD)(h+2*fy)||
       p[0x083a/2]||p[0x083c/2]||p[0x083e/2]!=(WORD)(w)||p[0x0840/2]!=(WORD)(h))goto freeblock;
    why=9;
    if(GetRgnBox((HRGN)p[0x061a/2],&box)==SIMPLEREGION&&dims(&box,w,h)){
        ok=1;
        if(keep){keep->us=block;keep->ud=(WORD FAR*)p;keep->screen=(HRGN)p[0x061a/2];keep->gap=(WORD)(h-p[0x00bc/2]);keep->fx=fx;keep->fy=fy;block=0;}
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


/* Stock Win3.0 read-only DC admission observation.
 * Our controlled calls create/save/select only their own fixture context.
 * Never walk GDI allocation tables or dereference a saved-record link.
 */
typedef struct {unsigned level,link,app,vis,savedVis,listed,kind;RECT box;int shape;} DCLOOK;
static const BYTE capSig[]={0x8b,0x5e,0x08,0x0b,0xdb,0x74,0x16,0x8b,0x1f,0x8b,0x5f,0x32,0x81,0x3f,0x00,0x03};
static const BYTE saveSig[]={0x8b,0x34,0x89,0x04,0x8b,0x84,0x9c,0x00,0xff,0x84,0x9c,0x00};
static const BYTE restoreSig[]={0x03,0x95,0x9c,0x00,0x7d,0x03,0xeb,0x30,0x90,0x83,0xfa,0x01,0x13,0xd0,0x39,0x95,0x9c,0x00,0x7e};
static const BYTE clipSig[]={0x8b,0x34,0x8b,0x4e,0x06,0x8b,0x44,0x0e,0x0b,0xc0,0x75,0x0d,0xe3,0x28,0x91,0xe8,0x89,0x02,0x74,0x28,0x89,0x44,0x0e,0xeb};
static const BYTE saveVisSig[]={0x8b,0xd8,0x8b,0x1f,0x8b,0x34,0x87,0x04,0x89,0x07};
static const BYTE restoreVisSig[]={0x8b,0x1d,0x8b,0x1f,0xb8,0xff,0xff,0x8b,0x0f,0xe3,0x2f};
static const BYTE visSig[]={0x8b,0x1f,0x8b,0x87,0xa0,0x00,0xf6,0x47,0x0a,0x02,0x74,0x04,0x8b,0x87,0xb4,0x00};
static int entry(HMODULE g,WORD ord,WORD seg,WORD off){
    FARPROC p=GetProcAddress(g,MAKEINTRESOURCE(ord));
    return p&&HIWORD((DWORD)p)==seg&&LOWORD((DWORD)p)==off;
}
static int gdiLook(HDC h,DCLOOK *item){
    HMODULE g=GetModuleHandle("GDI");
    FARPROC f=GetProcAddress(g,MAKEINTRESOURCE(80));
    SEGINFO info;
    const BYTE FAR *c;
    const WORD FAR *p;
    HGLOBAL block;
    DWORD len;
    DWORD check;
    WORD seg,obj,flags,region,d=(WORD)h;
    int ok=0;
    if(!h||!g||!f||LOWORD((DWORD)f)!=0x3c74||GetDeviceCaps(h,TECHNOLOGY)!=DT_RASDISPLAY)return 0;
    c=codeLock(f,0x52e3,&info);
    if(!c)return 0;
    seg=HIWORD((DWORD)f);
    if(info.cbSegment!=0x52e3||!entry(g,30,seg,0x536)||!entry(g,39,seg,0xa0a)||
       !entry(g,44,seg,0x13b6)||!entry(g,131,seg,0x1c5f)||
       !entry(g,129,seg,0x6f5)||!entry(g,130,seg,0x735)||
       !eq(c+0x720,saveVisSig,sizeof(saveVisSig))||!eq(c+0x757,restoreVisSig,sizeof(restoreVisSig))||
       !eq(c+0x3c86,capSig,sizeof(capSig))||!eq(c+0x571,saveSig,sizeof(saveSig))||
       !eq(c+0xa47,restoreSig,sizeof(restoreSig))||!eq(c+0x13f1,clipSig,sizeof(clipSig))||
       !eq(c+0x1c72,visSig,sizeof(visSig)))goto done;
    c+=0x3c74;
    if(c[0]!=0xb8||c[7]!=0x1e||c[8]!=0x8e||c[9]!=0xd8)goto done;
    seg=c[1]+((WORD)c[2]<<8);
    p=dataLock(seg,&block,&len);
    if(!p)goto done;
    if(d<=0xfffd&&(DWORD)d+2U<=len){
        obj=*(const WORD FAR *)MAKELONG(d,seg);
        if(obj&&obj<=0xff4a&&(DWORD)obj+0xb6U<=len){
            p=(const WORD FAR *)MAKELONG(obj,seg);
            flags=p[0x0a/2];
            /* These are slot values, never raw pointers to follow. */
            item->link=p[0];
            item->level=p[0x9c/2];
            item->app=p[0x0e/2];
            item->vis=p[(flags&2?0xb4:0xa0)/2];
            /* SaveVisRgn links through the current visible region, not
             * the DC stack. Inspect that exact directly named region
             * record only; never follow a nonzero saved region link. */
            check=(DWORD)item->vis+2U;
            if(item->vis&&item->vis<=0xfffd&&check<=len){
                region=*(const WORD FAR *)MAKELONG(item->vis,seg);
                if(region&&region<=0xfffd&&(DWORD)region+2U<=len){
                    item->savedVis=*(const WORD FAR *)MAKELONG(region,seg);
                    ok=item->level>=1&&item->level<=64;
                }
            }
        }
    }
    GlobalUnlock(block);
done:
    GlobalUnlock(info.h);
    return ok;
}

static int userLook(HDC h,DCLOOK *item){
    static const BYTE metricSig[]={0x8e,0xc0,0x1f,0x58,0x26,0x8b,0x87,0x9a,0,0xcb};
    static const BYTE init[]={0xbf,0x1e,0x06,0x2b,0xf6,0xa1,0x4e,0x07,0x89,0x05};
    static const BYTE stride[]={0x83,0xc7,0x12,0xa3,0x4e,0x07,0x46,0x83,0xfe,0x05,0x7c,0xbf};
    HMODULE u=GetModuleHandle("USER");
    FARPROC f=GetProcAddress(u,MAKEINTRESOURCE(179));
    FARPROC a=GetProcAddress(u,MAKEINTRESOURCE(168));
    SEGINFO m,code;
    const BYTE FAR *p;
    const BYTE FAR *q;
    const WORD FAR *s;
    HGLOBAL block;
    DWORD len;
    WORD segment=0,w=0,i;
    int ok=0;
    if(!f||LOWORD((DWORD)f)!=0x1e14)return 0;
    p=codeLock(f,0x1e33,&m);
    if(!p)return 0;
    if(!eq(p+0x1e29,metricSig,sizeof(metricSig)))goto done;
    a=GetProcAddress(u,MAKEINTRESOURCE(168));
    q=codePage(a,0x2234,&code);
    if(!q)goto done;
    ok=eq(q+0x2e2,init,sizeof(init))&&eq(q+0x31c,stride,sizeof(stride));
    GlobalUnlock(code.h);
    if(!ok)goto done;
    ok=0;
    _asm {
        xor ax,ax
        push ax
        call dword ptr f
        mov w,ax
        mov segment,es
    }
    s=dataLock(segment,&block,&len);
    if(!s)goto done;
    if(len>=0x0678&&w==(WORD)GetSystemMetrics(SM_CXSCREEN)&&s[0x009a/2]==w){
        item->listed=item->kind=0;
        for(i=0;i<5;i++){
            q=(const BYTE FAR *)MAKELONG(0x061e+18*i,segment);
            s=(const WORD FAR *)q;
            if(s[2]!=(WORD)h||!q[7])continue;
            ++item->listed;
            if(s[1]==0&&s[7]==0&&q[6]==0x41)item->kind=1;
        }
        ok=item->listed<=1;
    }
    GlobalUnlock(block);
done:
    GlobalUnlock(m.h);
    return ok;
}
static int look(HDC h,DCLOOK *item){
    memset(item,0,sizeof(*item));
    if(!gdiLook(h,item))return 0;
    item->shape=GetClipBox(h,&item->box);
    if(item->shape<=0||!userLook(h,item))return 0;
    return 1;
}
static int clean(const DCLOOK *x){return x->listed==1&&x->kind==1&&!x->app&&x->level==1&&!x->link&&!x->savedVis&&x->vis!=0;}
static void evidence(char *k,DCLOOK *x){
    char b[160];
    int n=wsprintf(b,"OBS %s LEVEL=%u LINK=%u APP=%u VIS=%u VISSAVE=%u LISTED=%u KIND=%u RECT=%d,%d,%d,%d\r\n",
        (LPSTR)k,x->level,!!x->link,!!x->app,!!x->vis,!!x->savedVis,x->listed,x->kind,
        x->box.left,x->box.top,x->box.right,x->box.bottom);
    _lwrite(logf,b,n);
}
typedef WORD (FAR PASCAL *VisAction)(HDC);
