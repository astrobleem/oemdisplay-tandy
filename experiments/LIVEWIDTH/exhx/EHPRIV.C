/* Original Windows 3.0 real mode: narrowly pinned read-only observations. */
#define WINVER 0x0300
#include <windows.h>
#include "EHPRIV.H"

static int eq(const BYTE FAR *p,const BYTE *q,unsigned n)
{
    unsigned i;
    for(i=0;i<n;i++) if(p[i]!=q[i]) return 0;
    return 1;
}
static const BYTE FAR *lock_code(FARPROC f,WORD bytes,int direct,SEGINFO *s)
{
    const BYTE FAR *p;
    SEGINFO recheck;
    s->h=0;s->cbSegment=0;
    if(!f) return 0;
    GetCodeInfo(f,s);
    if(!s->h || s->cbSegment!=bytes) return 0;
    p=GlobalLock(s->h);
    if(!p) return 0;
    GetCodeInfo(f,&recheck);
    if(LOWORD((DWORD)p) || !HIWORD((DWORD)p) ||
       (direct && HIWORD((DWORD)p)!=HIWORD((DWORD)f)) ||
       recheck.h!=s->h || recheck.cbSegment!=bytes) {
        GlobalUnlock(s->h);
        return 0;
    }
    return p;
}
static const BYTE FAR *lock_data(WORD selector,HGLOBAL *h,DWORD *length)
{
    DWORD binding;
    const BYTE FAR *p;
    if(selector<0x50 || selector>=0xa000) return 0;
    binding=GlobalHandle(selector);
    if(HIWORD(binding)!=selector || !LOWORD(binding)) return 0;
    *h=(HGLOBAL)LOWORD(binding);
    *length=GlobalSize(*h);
    p=GlobalLock(*h);
    if(!p) return 0;
    if(LOWORD((DWORD)p) || HIWORD((DWORD)p)!=selector || GlobalHandle(selector)!=binding) {
        GlobalUnlock(*h);
        return 0;
    }
    return p;
}
static int mode(void)
{
    return LOWORD(GetVersion())==3 && !(GetWinFlags()&(WF_PMODE|WF_STANDARD|WF_ENHANCED));
}
static int dims(const RECT *r,int w,int h)
{
    return !r->left && !r->top && r->right==w && r->bottom==h;
}
int eh_gdi_sample(HDC dc,int w,int h,EH_GDI *o)
{
    static const BYTE sig[]={0x8b,0x5e,0x08,0x0b,0xdb,0x74,0x16,0x8b,0x1f,0x8b,0x5f,0x32,0x81,0x3f,0x00,0x03};
    HMODULE gdi;
    FARPROC f;
    const BYTE FAR *c;
    const BYTE FAR *data;
    const WORD FAR *p;
    HGLOBAL hd;
    DWORD cb;
    SEGINFO cs;
    WORD selector,obj,table,d=(WORD)dc;
    EH_GDI t;
    RECT clip;
    int r=EH_LAYOUT_UNPROVED;
    if(!o || !d || !mode()) return r;
    gdi=GetModuleHandle("GDI");
    if(!gdi) return r;
    f=GetProcAddress(gdi,"GETDEVICECAPS");
    if(!f || f!=GetProcAddress(gdi,MAKEINTRESOURCE(80)) || LOWORD((DWORD)f)!=0x3c74)
        return r;
    c=lock_code(f,0x52e3,1,&cs);
    if(!c) return r;
    c+=0x3c74;
    if(c[0]!=0xb8 || c[7]!=0x1e || c[8]!=0x8e || c[9]!=0xd8 ||
       !eq(c+0x12,sig,sizeof(sig))) goto freecode;
    selector=c[1]+((WORD)c[2]<<8);
    data=lock_data(selector,&hd,&cb);
    if(!data) goto freecode;
    if(d>0xfffe || (DWORD)d+2U>cb) goto freedata;
    obj=*(const WORD FAR *)(data+d);
    if(!obj || obj>0xffcc || (DWORD)obj+0x34U>cb) goto freedata;
    table=*(const WORD FAR *)(data+obj+0x32);
    if(!table || table>0xfff0 || (DWORD)table+16U>cb) goto freedata;
    p=(const WORD FAR *)(data+table);
    t.dc=d;t.segment=selector;t.object=obj;t.table=table;t.code_bytes=cs.cbSegment;
    t.w=p[4];t.h=p[5];t.mm_w=p[2];t.mm_h=p[3];t.planes=p[7];t.bits=p[6];
    if(!t.w || !t.h || t.w>640 || t.h>256 || p[0]!=0x0300 || p[1]!=DT_RASDISPLAY ||
       GetDeviceCaps(dc,HORZRES)!=(int)t.w || GetDeviceCaps(dc,VERTRES)!=(int)t.h ||
       GetDeviceCaps(dc,HORZSIZE)!=(int)t.mm_w || GetDeviceCaps(dc,VERTSIZE)!=(int)t.mm_h ||
       GetDeviceCaps(dc,PLANES)!=(int)t.planes || GetDeviceCaps(dc,BITSPIXEL)!=(int)t.bits ||
       GetClipBox(dc,&clip)!=SIMPLEREGION || !dims(&clip,t.w,t.h) ||
       !PtVisible(dc,t.w-1,t.h-1) || PtVisible(dc,t.w,t.h-1) || PtVisible(dc,t.w-1,t.h))
        goto freedata;
    r=(t.w==(WORD)w && t.h==(WORD)h)?EH_LAYOUT_MATCH:EH_LAYOUT_WRONG_SIZE;
    *o=t;
freedata:
    GlobalUnlock(hd);
freecode:
    GlobalUnlock(cs.h);
    return r;
}

int eh_user_sample(int w,int h,EH_USER *o)
{
    static const BYTE metric_sig[]={0x8e,0xc0,0x1f,0x58,0x26,0x8b,0x87,0x9a,0,0xcb};
    static const BYTE init_sig[]={0xa1,0x7a,0x0b,0xd1,0xe0,0x03,0x06,0x10,0x0a,0xa3,0x26,0x08,
        0xa1,0x82,0x0b,0xd1,0xe0,0x03,0x06,0x1a,0x0a,0xa3,0x28,0x08};
    static const BYTE max_sig[]={0xa1,0x26,0x08,0x8b,0x16,0x28,0x08,0xa3,0xa8,0x07};
    static const BYTE track_sig[]={0xa1,0x32,0x08,0x8b,0x16,0x34,0x08,0xa3,0xb4,0x07};
    static const BYTE rgn_sig[]={0x8b,0x3e,0xfc,0x07,0x8b,0x5e,0x08,0x8b,0x77,0x02,0x0b,0xf6,0x75,0x07,
        0x8b,0x3e,0x1a,0x06,0xe9,0x5b,0x01};
    static const BYTE clip_sig[]={0x75,0x05,0xb9,0x3a,0x08,0x1e,0x07};
    HMODULE u;
    FARPROC f,clip;
    const BYTE FAR *home;
    const BYTE FAR *init_code=0;
    const BYTE FAR *move_code=0;
    const BYTE FAR *data;
    const WORD FAR *p;
    HGLOBAL hd;
    DWORD cb;
    SEGINFO hinfo,iinfo,minfo;
    EH_USER t;
    RECT rgn,desktop;
    WORD selector=0,reported=0,reseg=0,rew=0,fx,fy;
    int r=EH_LAYOUT_UNPROVED;
    if(!o || !mode()) return r;
    u=GetModuleHandle("USER");
    if(!u) return r;
    /* Make the stock FindWindow/MoveWindow code page resident without
     * changing window positions or calling the cursor-clip entry. */
    FindWindow(0,"__EXHX_LAYOUT_OBSERVATION_NO_WINDOW__");
    f=GetProcAddress(u,"GETSYSTEMMETRICS");
    clip=GetProcAddress(u,MAKEINTRESOURCE(16));
    if(!f || !clip || f!=GetProcAddress(u,MAKEINTRESOURCE(179)) ||
       LOWORD((DWORD)f)!=0x1e14 || LOWORD((DWORD)clip)!=0x4d0c ||
       HIWORD((DWORD)f)!=HIWORD((DWORD)clip)) return r;
    home=lock_code(f,0x9292,1,&hinfo);
    if(!home) return r;
    if(!eq(home+0x1e29,metric_sig,sizeof(metric_sig)) ||
       !eq(home+0x16a4,rgn_sig,sizeof(rgn_sig)) ||
       !eq(home+0x4d18,clip_sig,sizeof(clip_sig))) goto release;
    init_code=lock_code(GetProcAddress(u,MAKEINTRESOURCE(168)),0x2234,0,&iinfo);
    move_code=lock_code(GetProcAddress(u,MAKEINTRESOURCE(56)),0x1e9e,0,&minfo);
    if(!init_code || !move_code || !eq(init_code+0x1fdf,init_sig,sizeof(init_sig)) ||
       !eq(move_code+0x1998,max_sig,sizeof(max_sig)) ||
       !eq(move_code+0x1a04,track_sig,sizeof(track_sig))) goto release;
    _asm {
        xor ax,ax
        push ax
        call dword ptr f
        mov reported,ax
        mov selector,es
    }
    data=lock_data(selector,&hd,&cb);
    if(!data) goto release;
    if(cb<0x0a1c) goto freedata;
    _asm {
        xor ax,ax
        push ax
        call dword ptr f
        mov rew,ax
        mov reseg,es
    }
    if(rew!=reported || reseg!=selector) goto freedata;
    p=(const WORD FAR *)data;
    t.segment=selector;t.code_bytes=hinfo.cbSegment;t.region=p[0x061a/2];
    t.w=p[0x009a/2]; t.h=p[0x009c/2];
    t.full_w=p[0x00ba/2]; t.full_h=p[0x00bc/2];
    t.max_w=p[0x0826/2]; t.max_h=p[0x0828/2];
    t.track_w=p[0x0832/2]; t.track_h=p[0x0834/2];
    fx=GetSystemMetrics(SM_CXFRAME); fy=GetSystemMetrics(SM_CYFRAME);
    if(t.w!=reported || t.w!=(WORD)GetSystemMetrics(SM_CXSCREEN) ||
       t.h!=(WORD)GetSystemMetrics(SM_CYSCREEN) ||
       t.full_w!=(WORD)GetSystemMetrics(SM_CXFULLSCREEN) ||
       t.full_h!=(WORD)GetSystemMetrics(SM_CYFULLSCREEN) ||
       p[0x0a10/2]!=t.w || p[0x0a1a/2]!=t.h ||
       t.max_w!=t.w+2U*fx || t.max_h!=t.h+2U*fy ||
       t.track_w!=t.max_w || t.track_h!=t.max_h ||
       p[0x083a/2] || p[0x083c/2] || p[0x083e/2]!=t.w || p[0x0840/2]!=t.h ||
       !t.region || GetRgnBox((HRGN)t.region,&rgn)!=SIMPLEREGION ||
       !dims(&rgn,t.w,t.h) || !GetDesktopWindow()) goto freedata;
    GetClientRect(GetDesktopWindow(),&desktop);
    if(!dims(&desktop,t.w,t.h)) goto freedata;
    r=(t.w==(WORD)w && t.h==(WORD)h)?EH_LAYOUT_MATCH:EH_LAYOUT_WRONG_SIZE;
    *o=t;
freedata:
    GlobalUnlock(hd);
release:
    if(move_code) GlobalUnlock(minfo.h);
    if(init_code) GlobalUnlock(iinfo.h);
    GlobalUnlock(hinfo.h);
    return r;
}


static int dc_entry(HMODULE g,WORD ord,WORD segment,WORD offset)
{
    FARPROC f=GetProcAddress(g,MAKEINTRESOURCE(ord));
    return f && HIWORD((DWORD)f)==segment && LOWORD((DWORD)f)==offset;
}
/* Observe only directly named slots inside a bounded stock data segment.
 * A saved link is a reason to refuse mutation, never an address to follow. */
int eh_dc_context(HDC dc,int w,int h,EH_CONTEXT *o)
{
    static const BYTE capsig[]={0x8b,0x5e,0x08,0x0b,0xdb,0x74,0x16,0x8b,0x1f,0x8b,0x5f,0x32,0x81,0x3f,0x00,0x03};
    static const BYTE save[]={0x8b,0x34,0x89,0x04,0x8b,0x84,0x9c,0x00,0xff,0x84,0x9c,0x00};
    static const BYTE restore[]={0x03,0x95,0x9c,0x00,0x7d,0x03,0xeb,0x30,0x90,0x83,0xfa,0x01,0x13,0xd0,0x39,0x95,0x9c,0x00,0x7e};
    static const BYTE app[]={0x8b,0x34,0x8b,0x4e,0x06,0x8b,0x44,0x0e,0x0b,0xc0,0x75,0x0d,0xe3,0x28,0x91,0xe8,0x89,0x02,0x74,0x28,0x89,0x44,0x0e,0xeb};
    static const BYTE vis[]={0x8b,0x1f,0x8b,0x87,0xa0,0x00,0xf6,0x47,0x0a,0x02,0x74,0x04,0x8b,0x87,0xb4,0x00};
    static const BYTE select_vis[]={0x8b,0x34,0x8d,0xbc,0xa0,0x00,0xf6,0x44,0x0a,0x02,0x74,0x03,0x83,0xc7,0x14};
    static const BYTE save_vis[]={0x8b,0xd8,0x8b,0x1f,0x8b,0x34,0x87,0x04,0x89,0x07};
    static const BYTE restore_vis[]={0x8b,0x1d,0x8b,0x1f,0xb8,0xff,0xff,0x8b,0x0f,0xe3,0x2f};
    HMODULE g;
    FARPROC f;
    SEGINFO cs;
    const BYTE FAR *c;
    const BYTE FAR *data;
    const WORD FAR *p;
    HGLOBAL hd;
    DWORD cb;
    WORD d=(WORD)dc,selector,obj,rgn;
    EH_CONTEXT t;
    int ok=0;
    if(!o || !d || !mode() || w!=640 || h!=256) return 0;
    g=GetModuleHandle("GDI");
    if(!g) return 0;
    f=GetProcAddress(g,MAKEINTRESOURCE(80));
    if(!f || LOWORD((DWORD)f)!=0x3c74 || f!=GetProcAddress(g,"GETDEVICECAPS"))return 0;
    c=lock_code(f,0x52e3,1,&cs);
    if(!c) return 0;
    selector=HIWORD((DWORD)f);
    if(!dc_entry(g,30,selector,0x536) || !dc_entry(g,39,selector,0xa0a) ||
       !dc_entry(g,44,selector,0x13b6) || !dc_entry(g,105,selector,0x1443) ||
       !dc_entry(g,129,selector,0x6f5) || !dc_entry(g,130,selector,0x735) ||
       !dc_entry(g,131,selector,0x1c5f) ||
       !eq(c+0x3c86,capsig,sizeof(capsig)) || !eq(c+0x571,save,sizeof(save)) ||
       !eq(c+0xa47,restore,sizeof(restore)) || !eq(c+0x13f1,app,sizeof(app)) ||
       !eq(c+0x1452,select_vis,sizeof(select_vis)) || !eq(c+0x720,save_vis,sizeof(save_vis)) ||
       !eq(c+0x757,restore_vis,sizeof(restore_vis)) || !eq(c+0x1c72,vis,sizeof(vis))) goto freecode;
    c+=0x3c74;
    if(c[0]!=0xb8 || c[7]!=0x1e || c[8]!=0x8e || c[9]!=0xd8) goto freecode;
    selector=c[1]+((WORD)c[2]<<8);
    data=lock_data(selector,&hd,&cb);
    if(!data) goto freecode;
    if(d>0xfffe || (DWORD)d+2U>cb)goto freedata;
    obj=*(const WORD FAR *)(data+d);
    if(!obj || obj>0xff4a || (DWORD)obj+0xb6U>cb)goto freedata;
    p=(const WORD FAR *)(data+obj);
    t.object=obj;t.level=p[0x9c/2];t.saved=p[0];t.app=p[0x0e/2];
    t.vis=p[(p[0x0a/2]&2 ? 0xb4 : 0xa0)/2];
    if(!t.level || t.level>64 || !t.vis || t.vis>0xfffe || (DWORD)t.vis+2U>cb) goto freedata;
    rgn=*(const WORD FAR *)(data+t.vis);
    if(!rgn || rgn>0xfffe || (DWORD)rgn+2U>cb) goto freedata;
    t.saved_vis=*(const WORD FAR *)(data+rgn);
    t.visible.left=t.visible.top=t.visible.right=t.visible.bottom=-1;
    t.effective=t.visible;t.application=t.visible;
    t.vis_shape=GetRgnBox((HRGN)t.vis,&t.visible);
    t.clip_shape=GetClipBox(dc,&t.effective);
    t.app_shape=t.app?GetRgnBox((HRGN)t.app,&t.application):0;
    if(t.vis_shape<NULLREGION || t.vis_shape>COMPLEXREGION ||
       t.clip_shape<NULLREGION || t.clip_shape>COMPLEXREGION ||
       (t.app && (t.app_shape<NULLREGION || t.app_shape>COMPLEXREGION)) ||
       GetDeviceCaps(dc,TECHNOLOGY)!=DT_RASDISPLAY ||
       GetDeviceCaps(dc,HORZRES)!=w || GetDeviceCaps(dc,VERTRES)!=h)goto freedata;
    t.flags=0;
    if(t.app)t.flags|=EH_CTX_APP;
    if(t.level!=1 || t.saved)t.flags|=EH_CTX_SAVE_DC;
    if(t.vis_shape!=SIMPLEREGION || !dims(&t.visible,w,h))t.flags|=EH_CTX_RAW;
    if(t.saved_vis)t.flags|=EH_CTX_SAVE_VIS;
    if(!t.flags && (t.clip_shape!=SIMPLEREGION || !dims(&t.effective,w,h)))goto freedata;
    *o=t;
    ok=1;
freedata:
    GlobalUnlock(hd);
freecode:
    GlobalUnlock(cs.h);
    return ok;
}


/* This is the exact five-entry USER GetDC cache, not a global GDI census. */
int eh_user_dces(EH_CENSUS *o)
{
    static const BYTE metric_sig[]={0x8e,0xc0,0x1f,0x58,0x26,0x8b,0x87,0x9a,0,0xcb};
    static const BYTE cache_init[]={0xbf,0x1e,0x06,0x2b,0xf6,0xa1,0x4e,0x07,0x89,0x05};
    static const BYTE cache_stride[]={0x83,0xc7,0x12,0xa3,0x4e,0x07,0x46,0x83,0xfe,0x05,0x7c,0xbf};
    const BYTE FAR *metric;
    const BYTE FAR *init;
    const BYTE FAR *data;
    const BYTE FAR *at;
    const WORD FAR *p;
    FARPROC f;
    HMODULE u;
    HGLOBAL hd;
    SEGINFO c,i;
    DWORD cb;
    WORD width_actual=0,selector=0;
    EH_CENSUS t;
    unsigned a,b;
    int ok=0;
    if(!o || !mode())return 0;
    u=GetModuleHandle("USER");
    if(!u)return 0;
    f=GetProcAddress(u,MAKEINTRESOURCE(179));
    if(!f || f!=GetProcAddress(u,"GETSYSTEMMETRICS") || LOWORD((DWORD)f)!=0x1e14)return 0;
    metric=lock_code(f,0x9292,1,&c);
    if(!metric)return 0;
    init=lock_code(GetProcAddress(u,MAKEINTRESOURCE(168)),0x2234,0,&i);
    if(!init)goto freecode;
    if(!eq(metric+0x1e29,metric_sig,sizeof(metric_sig)) ||
       !eq(init+0x2e2,cache_init,sizeof(cache_init)) ||
       !eq(init+0x31c,cache_stride,sizeof(cache_stride)))goto freeinit;
    _asm {
        xor ax,ax
        push ax
        call dword ptr f
        mov width_actual,ax
        mov selector,es
    }
    data=lock_data(selector,&hd,&cb);
    if(!data)goto freeinit;
    if(cb<0x061e+18U*EH_DCE_SLOTS || width_actual!=(WORD)GetSystemMetrics(SM_CXSCREEN) ||
       *(const WORD FAR *)(data+0x009a)!=width_actual)goto freedata;
    t.active=t.screen=0;
    for(a=0;a<EH_DCE_SLOTS;a++){
        at=data+0x061e+18U*a;p=(const WORD FAR *)at;
        t.slots[a].target=p[1];t.slots[a].hdc=p[2];t.slots[a].paired=p[7];
        t.slots[a].flags=at[6];t.slots[a].refs=at[7];
        if(t.slots[a].refs){
            if(!t.slots[a].hdc)goto freedata;
            ++t.active;
            for(b=0;b<a;b++)if(t.slots[b].refs && t.slots[b].hdc==t.slots[a].hdc)goto freedata;
            if(t.slots[a].flags==0x41 && !t.slots[a].target && !t.slots[a].paired)++t.screen;
        }
    }
    *o=t;ok=1;
freedata:
    GlobalUnlock(hd);
freeinit:
    GlobalUnlock(i.h);
freecode:
    GlobalUnlock(c.h);
    return ok;
}

typedef unsigned (FAR PASCAL *CanonicalRows)(LPSTR,unsigned,unsigned);
WORD eh_back_stage,eh_back_code_size;
DWORD eh_back_data_a,eh_back_data_b;
int eh_hpxy_backing(EH_BACKING *o)
{
    static const BYTE row_prefix[]={0x50,0x52,0x3d,0xc8,0x00,0x72,0x08,0x2d,0xc8,0x00,0xba};
    static const BYTE row_mid[]={0xeb,0x03,0xba};
    static const BYTE row_end[]={0x8e,0xda,0xba,0x40,0x01,0xf7,0xe2,0x8b,0xf0,0x5a,0x58,0xc3};
    static const BYTE row_caller[]={0xe8,0x86,0xf9,0xb9,0xa0,0x00,0xf3,0xa5,0x1f,0x81,0x46,0xf8,0x40,0x01};
    HMODULE mod;
    FARPROC f;
    CanonicalRows rows;
    const BYTE FAR *code;
    const BYTE FAR *main_band;
    const BYTE FAR *tail_band;
    HGLOBAL main_h,tail_h;
    SEGINFO cs;
    EH_BACKING t;
    DWORD first_linear,tail_linear;
    static BYTE a[320],b[320];
    int ok=0;
    eh_back_stage=1;eh_back_code_size=0;eh_back_data_a=eh_back_data_b=0;
    if(!o || !mode())return 0;
    mod=GetModuleHandle("DISPLAY");
    if(!mod)return 0;
    eh_back_stage=2;
    f=GetProcAddress(mod,"XYROWS");
    if(!f || f!=GetProcAddress(mod,MAKEINTRESOURCE(108)) || LOWORD((DWORD)f)!=0x06a2)return 0;
    /* Runtime fixups at +0079 (tail) and +007e (main) are the only
     * wildcards in the anchored XYRows -> xy_row operand signature. */
    eh_back_stage=3;
    cs.cbSegment=0;GetCodeInfo(f,&cs);eh_back_code_size=cs.cbSegment;
    code=lock_code(f,0x4e5e,1,&cs);
    if(!code)code=lock_code(f,0x4e5f,1,&cs);
    if(!code)return 0;
    eh_back_stage=4;
    if(!eq(code+0x06e5,row_caller,sizeof(row_caller)) ||
       !eq(code+0x006e,row_prefix,sizeof(row_prefix)) || !eq(code+0x007b,row_mid,sizeof(row_mid)) ||
       !eq(code+0x0080,row_end,sizeof(row_end)))goto freecode;
    t.module=mod;t.entry_seg=HIWORD((DWORD)f);
    t.tail_seg=code[0x79]+((WORD)code[0x7a]<<8);
    t.main_seg=code[0x7e]+((WORD)code[0x7f]<<8);
    eh_back_stage=5;
    first_linear=(DWORD)t.main_seg<<4;tail_linear=(DWORD)t.tail_seg<<4;
    if(first_linear+64000UL>0xa0000UL || tail_linear+17920UL>0xa0000UL ||
       !(first_linear+64000UL<=tail_linear || tail_linear+17920UL<=first_linear))goto freecode;
    eh_back_stage=6;
    main_band=lock_data(t.main_seg,&main_h,&t.main_bytes);
    if(!main_band)goto freecode;
    eh_back_stage=7;
    tail_band=lock_data(t.tail_seg,&tail_h,&t.tail_bytes);
    if(!tail_band)goto freemain;
    eh_back_stage=8;
    eh_back_data_a=t.main_bytes;eh_back_data_b=t.tail_bytes;
    /* Win3.0's allocation can include more than the driver uses. Require
     * both complete canonical extents, and disjoint actual allocations;
     * the only bands read remain the 64000 and 17920 owned row ranges. */
    if(main_h==tail_h || t.main_bytes<64000UL || t.tail_bytes<17920UL ||
       t.main_bytes>65536UL || t.tail_bytes>65536UL ||
       first_linear+t.main_bytes>0xa0000UL || tail_linear+t.tail_bytes>0xa0000UL ||
       !(first_linear+t.main_bytes<=tail_linear || tail_linear+t.tail_bytes<=first_linear))goto freetail;
    t.main_handle=main_h;t.tail_handle=tail_h;
    eh_back_stage=9;
    rows=(CanonicalRows)f;
    if(rows((LPSTR)a,199,1)!=320 || rows((LPSTR)b,200,1)!=320 ||
       !eq(main_band+63680U,a,320) || !eq(tail_band,b,320))goto freetail;
    /* Two distinct non-identical row samples from distinct allocations. */
    eh_back_stage=10;
    if(eq((const BYTE FAR *)a,b,320))goto freetail;
    *o=t;ok=1;eh_back_stage=0;
freetail:
    GlobalUnlock(tail_h);
freemain:
    GlobalUnlock(main_h);
freecode:
    GlobalUnlock(cs.h);
    return ok;
}


/* 3.0 local heap observation is anchored to this real mode KERNEL, not
 * the 3.1 DDK's HeapInfo. In particular the history roots differ by 2. */
static int lspan(DWORD n,DWORD off,DWORD count)
{
    return n<=0x10000UL && off<n && count<=n-off;
}
static WORD lword(const BYTE FAR *p,WORD off)
{
    return *(const WORD FAR *)(p+off);
}
static int larena(const BYTE FAR *p,DWORD n,WORD first,WORD last,
                  WORD at,WORD type,WORD *end)
{
    WORD prev,prev_raw,after;
    if((at&3) || at<=first || at>=last || !lspan(n,at,6))return 0;
    prev_raw=lword(p,at);
    prev=prev_raw&0xfffcU;
    after=lword(p,at+2);
    if((prev_raw&3)!=type || prev<first || prev>=at || after<=at ||
       after>last || (after&3) || !lspan(n,prev,4) || !lspan(n,after,4))
        return 0;
    if(lword(p,prev+2)!=at || (lword(p,after)&0xfffcU)!=at)return 0;
    *end=after;
    return 1;
}
WORD eh_inventory_stage,eh_alloc_len,eh_alloc_handle,eh_alloc_seg,eh_init_len,eh_init_handle;
DWORD eh_alloc_mapped,eh_alloc_bound,eh_init_mapped,eh_init_bound;
int eh_gdi_inventory(HDC held,EH_GDI_INVENTORY *out)
{
    static const BYTE k_table[]={0x33,0xc0,0x8b,0xd9,0x43,0xd1,0xe3,0xd1,0xe3,0x51,0xe8,0x29,0x08,0x59,
        0x0b,0xc0,0x74,0x12,0x8b,0xd8,0x87,0x5d,0x0e,0x57,0x8b,0xf8,0x89,0x0d,
        0x47,0x47,0xe8,0xf4,0xc8,0x89,0x1d,0x5f,0x8b,0xc8};
    static const BYTE k_alloc[]={0x89,0x04,0x8b,0xd8,0x89,0x77,0xfe,0x80,0x4f,0xfa,0x02,0x8b,0xc6};
    static const BYTE k_free[]={0x0b,0xf6,0x74,0x10,0xb8,0xff,0xff,0x87,0x44,0x02,0x40,0x74,0x0a,
        0x8b,0xc6,0x87,0x45,0x10,0x89,0x04};
    static const BYTE k_active[]={0x33,0xc0,0x8b,0x4c,0x02,0x41,0x74,0x08,0x49,0x80,0xe1,0x40,0x75,0x02,0x8b,0x04};
    static const BYTE k_sig[]={0xc7,0x45,0x22,0x4c,0x48};
    static const BYTE k_root[]={0x89,0x5d,0x08,0x89,0x3e,0x06,0x00};
    static const BYTE create_size[]={0xb8,0xc0,0x00,0xe8,0x5b,0x04};
    static const BYTE create_type[]={0x83,0xc7,0x02,0xb8,0x07,0x00,0xab,0x8a,0x5e,0xfc,0x83,0xe3,0x01};
    static const BYTE create_alloc[]={0xff,0x36,0xa8,0x03,0x50};
    static const BYTE close_type[]={0x8b,0x3c,0x89,0x46,0xe8,0x8b,0x4d,0x02,0x83,0xf9,0x07,0x74,0x21,
        0x83,0xf9,0x09,0x74,0x03,0xe9};
    const BYTE FAR *k;
    const BYTE FAR *ki;
    const BYTE FAR *g;
    const BYTE FAR *data;
    HMODULE kernel,gdi;
    FARPROC fa,fi,fg;
    SEGINFO ainfo,iinfo,ginfo;
    HGLOBAL block,kh,ih;
    DWORD cb,bytes;
    int k_resident=0,i_resident=0;
    WORD heap,first,last,table,end,entry,flags,obj,next,n,i,j,alloc_data,caps,seg,found=0;
    WORD spans[32][2];
    EH_GDI heldrow;
    EH_GDI_INVENTORY t;
    int ok=0;
    eh_inventory_stage=1;
    eh_alloc_mapped=eh_alloc_bound=eh_init_mapped=eh_init_bound=0;
    if(!out || eh_gdi_sample(held,640,256,&heldrow)!=EH_LAYOUT_MATCH)return 0;
    kernel=GetModuleHandle("KERNEL");gdi=GetModuleHandle("GDI");
    if(!kernel || !gdi)return 0;
    fa=GetProcAddress(kernel,"LOCALALLOC");
    fi=GetProcAddress(kernel,"LOCALINIT");
    fg=GetProcAddress(gdi,"GETDEVICECAPS");
    if(!fa || !fi || !fg || LOWORD((DWORD)fa)!=0x6578 || LOWORD((DWORD)fg)!=0x3c74 ||
       fa!=GetProcAddress(kernel,MAKEINTRESOURCE(5)) ||
       fi!=GetProcAddress(kernel,MAKEINTRESOURCE(4)))return 0;
    eh_inventory_stage=2;
    ainfo.h=ainfo.cbSegment=0;GetCodeInfo(fa,&ainfo);
    eh_alloc_len=ainfo.cbSegment;eh_alloc_handle=ainfo.h;
    eh_alloc_seg=HIWORD((DWORD)fa);
    k=lock_code(fa,0xbc22,0,&ainfo);
    if(!k){
        eh_alloc_mapped=GlobalHandle(eh_alloc_seg);
        k=lock_data(eh_alloc_seg,&kh,&eh_alloc_bound);
        if(!k)return 0;
        k_resident=1;
        if(eh_alloc_bound<0x65c7UL+sizeof(k_alloc) || eh_alloc_bound>0x10000UL)goto freek;
    }
    eh_inventory_stage=20;
    iinfo.h=iinfo.cbSegment=0;GetCodeInfo(fi,&iinfo);
    eh_init_len=iinfo.cbSegment;eh_init_handle=iinfo.h;
    ki=lock_code(fi,0x2589,0,&iinfo);
    if(!ki){
        if(LOWORD((DWORD)fi)!=0x2425)goto freek;
        eh_init_mapped=GlobalHandle(HIWORD((DWORD)fi));
        ki=lock_data(HIWORD((DWORD)fi),&ih,&eh_init_bound);
        if(!ki)goto freek;
        i_resident=1;
        if(eh_init_bound<0x24d9UL+sizeof(k_root) || eh_init_bound>0x10000UL)goto freei;
    }
    eh_inventory_stage=21;
    g=lock_code(fg,0x52e3,1,&ginfo);
    if(!g)goto freei;
    eh_inventory_stage=3;
    if(!eq(k+0x6503,k_table,sizeof(k_table)) || !eq(k+0x65c7,k_alloc,sizeof(k_alloc)) ||
       !eq(k+0x22ef,k_free,sizeof(k_free)) || !eq(k+0x2308,k_active,sizeof(k_active)) ||
       !eq(ki+0x24c3,k_sig,sizeof(k_sig)) || !eq(ki+0x24d9,k_root,sizeof(k_root)) ||
       !eq(g+0x00c7,create_size,sizeof(create_size)) || !eq(g+0x0121,create_type,sizeof(create_type)) ||
       !eq(g+0x0528,create_alloc,sizeof(create_alloc)) || !eq(g+0x07c5,close_type,sizeof(close_type)))
        goto freeg;
    seg=g[0x3c75]+((WORD)g[0x3c76]<<8);
    if(seg!=heldrow.segment)goto freeg;
    data=lock_data(seg,&block,&cb);
    if(!data)goto freeg;
    eh_inventory_stage=4;
    if(!lspan(cb,0,0x03aa))goto freedata;
    alloc_data=lword(data,0x03a8);
    heap=lword(data,6);
    if(!(alloc_data&2) || (heap&3) || heap<0x03aa || !lspan(cb,heap,0x24) ||
       lword(data,heap+0x22)!=0x484c || lword(data,heap+0x1c)!=0)goto freedata;
    first=lword(data,heap+6);last=lword(data,heap+8);
    if((first&3) || (last&3) || first>=heap || last<=heap ||
       !lspan(cb,first,4) || !lspan(cb,last,4) ||
       lword(data,first)!=(WORD)(first|1) || lword(data,last+2)!=last ||
       !lword(data,heap+4) || lword(data,heap+4)>4096)goto freedata;
    t.tables=t.slots=t.allocated=t.count=0;t.target_caps=heldrow.table;t.allocator_flags=alloc_data;
    table=lword(data,heap+0x0e);
    if(!table)goto freedata;
    while(table){
        eh_inventory_stage=5;
        if(t.tables==32 || table<4 || !larena(data,cb,first,last,table-4,1,&end) ||
           !lspan(cb,table,4))goto freedata;
        n=lword(data,table);
        bytes=4UL+4UL*n;
        if(!n || (DWORD)t.slots+n>2048UL || !lspan(cb,table,bytes) || (DWORD)table+bytes>end)
            goto freedata;
        for(i=0;i<t.tables;i++)if(table<spans[i][1] && end>spans[i][0])goto freedata;
        spans[t.tables][0]=table;spans[t.tables][1]=end;
        ++t.tables;t.slots+=n;
        next=lword(data,(WORD)((DWORD)table+bytes-2U));
        for(i=0;i<n;i++){
            entry=table+2+4*i;flags=lword(data,entry+2);
            if(flags==0xffffU || (flags&0x40))continue;
            eh_inventory_stage=6;
            obj=lword(data,entry);
            if(obj<6 || !larena(data,cb,first,last,obj-6,3,&end) ||
               (DWORD)obj+4U>end || lword(data,obj-2)!=entry)goto freedata;
            ++t.allocated;
            /* Only exact size-supported type-7 device objects whose caps
             * are the separately proved target screen table. Classify
             * memory separately; no saved-state or region link is read. */
            if(lword(data,obj+2)!=7 || (DWORD)obj+0xc0U>end)continue;
            caps=lword(data,obj+0x32);
            if(caps!=t.target_caps)continue;
            eh_inventory_stage=7;
            if(t.count==EH_GDI_CAPACITY)goto freedata;
            for(j=0;j<t.count;j++)if(t.items[j].handle==entry || t.items[j].object==obj)goto freedata;
            t.items[t.count].handle=entry;t.items[t.count].object=obj;
            t.items[t.count].bytes=end-obj;t.items[t.count].flags=lword(data,obj+0x0a);
            ++t.count;
            if(entry==(WORD)held && obj==heldrow.object)found=1;
        }
        table=next;
    }
    if(!found || lword(data,heap+0x1c)!=0)goto freedata;
    for(i=t.count;i<EH_GDI_CAPACITY;i++){
        t.items[i].handle=0;t.items[i].object=0;t.items[i].bytes=0;t.items[i].flags=0;
    }
    *out=t;ok=1;eh_inventory_stage=0;
freedata:
    GlobalUnlock(block);
freeg:
    GlobalUnlock(ginfo.h);
freei:
    GlobalUnlock(i_resident?ih:iinfo.h);
freek:
    GlobalUnlock(k_resident?kh:ainfo.h);
    return ok;
}

static int same_box(const RECT *a,const RECT *b)
{
    return a->left==b->left && a->top==b->top &&
           a->right==b->right && a->bottom==b->bottom;
}

static int same_context(const EH_CONTEXT *a,const EH_CONTEXT *b)
{
    return a->object==b->object && a->level==b->level && a->saved==b->saved &&
        a->app==b->app && a->vis==b->vis && a->saved_vis==b->saved_vis &&
        a->flags==b->flags && a->vis_shape==b->vis_shape &&
        a->clip_shape==b->clip_shape && a->app_shape==b->app_shape &&
        same_box(&a->visible,&b->visible) && same_box(&a->effective,&b->effective) &&
        same_box(&a->application,&b->application);
}

static int same_candidates(const EH_GDI_INVENTORY *a,const EH_GDI_INVENTORY *b)
{
    unsigned i;
    if(a->count>EH_GDI_CAPACITY || b->count>EH_GDI_CAPACITY ||
       a->tables!=b->tables || a->slots!=b->slots || a->allocated!=b->allocated ||
       a->count!=b->count || a->target_caps!=b->target_caps ||
       a->allocator_flags!=b->allocator_flags)return 0;
    for(i=0;i<a->count;i++){
        const EH_GDI_DCOBJ *x=&a->items[i],*y=&b->items[i];
        if(x->handle!=y->handle || x->object!=y->object ||
           x->bytes!=y->bytes || x->flags!=y->flags)return 0;
    }
    return 1;
}

int eh_prepare_witness(HDC anchor,DWORD serial,EH_WITNESS *out)
{
    EH_WITNESS t;
    EH_CONTEXT last;
    if(!out)return EH_CHECK_UNPROVED;
    /* No observation carries forward through a failed prepare. */
    out->serial=0;
    out->anchor=0;
    if(!anchor || !serial)return EH_CHECK_UNPROVED;
    if(!eh_dc_context(anchor,640,256,&t.ctx))return EH_CHECK_UNPROVED;
    if(t.ctx.flags)return EH_CHECK_CONTEXT_CHANGED;
    if(!eh_gdi_inventory(anchor,&t.candidates) ||
       !eh_dc_context(anchor,640,256,&last))return EH_CHECK_UNPROVED;
    if(!same_context(&t.ctx,&last))return EH_CHECK_CONTEXT_CHANGED;
    t.anchor=anchor;t.serial=serial;*out=t;
    return EH_CHECK_READY;
}

int eh_check_witness(HDC anchor,DWORD serial,EH_WITNESS *once)
{
    EH_CONTEXT ctx,last;
    EH_GDI_INVENTORY now;
    DWORD prior;
    if(!once)return EH_CHECK_UNPROVED;
    prior=once->serial;
    once->serial=0; /* one-shot even on refusal */
    if(!prior)return EH_CHECK_UNPROVED;
    if(serial!=prior || !anchor || anchor!=once->anchor)return EH_CHECK_OWNER_CHANGED;
    if(!eh_dc_context(anchor,640,256,&ctx))return EH_CHECK_UNPROVED;
    if(!same_context(&ctx,&once->ctx))return EH_CHECK_CONTEXT_CHANGED;
    if(!eh_gdi_inventory(anchor,&now) ||
       !eh_dc_context(anchor,640,256,&last))return EH_CHECK_UNPROVED;
    if(!same_context(&last,&once->ctx))return EH_CHECK_CONTEXT_CHANGED;
    if(!same_candidates(&now,&once->candidates))return EH_CHECK_CANDIDATES_CHANGED;
    return EH_CHECK_READY;
}

/* Every listed HDC is explicitly held and supplied by the caller for the
 * entire synchronous call. No handle or pointer is followed for an unlisted
 * object. Even EH_CLOSURE_ALL_LISTED is scoped observation, not a write gate. */
int eh_display_coverage(HDC anchor,const HDC *held,unsigned n,EH_COVERAGE *out)
{
    EH_GDI_INVENTORY inv;
    EH_CENSUS user;
    EH_COVERAGE t;
    EH_GDI check;
    unsigned i,j,k,found,anchor_seen=0;
    if(!held || !anchor || !out || n<1 || n>EH_GDI_CAPACITY)return EH_CLOSURE_UNPROVED;
    if(!eh_gdi_inventory(anchor,&inv) || !eh_user_dces(&user))return EH_CLOSURE_UNPROVED;
    for(i=0;i<n;i++){
        if(!held[i])return EH_CLOSURE_UNPROVED;
        for(j=0;j<i;j++)if(held[i]==held[j])return EH_CLOSURE_UNPROVED;
        for(j=0;j<inv.count && (WORD)held[i]!=inv.items[j].handle;j++) {}
        if(j==inv.count || eh_gdi_sample(held[i],640,256,&check)!=EH_LAYOUT_MATCH ||
           check.object!=inv.items[j].object || check.table!=inv.target_caps)
            return EH_CLOSURE_UNPROVED;
        if(held[i]==anchor)anchor_seen=1;
    }
    if(!anchor_seen)return EH_CLOSURE_UNPROVED;
    t.candidates=inv.count;t.listed=n;t.unknown=0;t.unknown_memory=0;
    t.unknown_with_user=t.unknown_active_user=t.unknown_outside_user=t.unknown_nonmem_outside=0;
    for(i=0;i<inv.count;i++){
        for(j=0;j<n && (WORD)held[j]!=inv.items[i].handle;j++) {}
        if(j<n)continue;
        ++t.unknown;
        if(inv.items[i].flags&1)++t.unknown_memory;
        found=0;
        for(k=0;k<EH_DCE_SLOTS;k++)if(user.slots[k].hdc==inv.items[i].handle){
            if(user.slots[k].refs)++t.unknown_active_user;
            found=1;
        }
        if(found)++t.unknown_with_user;
        else {
            ++t.unknown_outside_user;
            if(!(inv.items[i].flags&1))++t.unknown_nonmem_outside;
        }
    }
    if(t.listed+t.unknown!=t.candidates)return EH_CLOSURE_UNPROVED;
    *out=t;
    return t.unknown?EH_CLOSURE_UNLISTED:EH_CLOSURE_ALL_LISTED;
}
