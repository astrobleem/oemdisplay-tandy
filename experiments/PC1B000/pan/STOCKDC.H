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


static int cursorBounds(int w,int h){
    static const BYTE prefix[]={0x1e,0x50,0xb8};
    static const BYTE clamp[]={
        0x8e,0xd8,0x58,0x3b,0x06,0x75,0x00,0x7d,0x03,0xa1,0x75,0x00,
        0x3b,0x06,0x79,0x00,0x7c,0x04,0xa1,0x79,0x00,0x48,0xa3,0x6d,0x00,
        0x3b,0x1e,0x77,0x00,0x7d,0x04,0x8b,0x1e,0x77,0x00,
        0x3b,0x1e,0x7b,0x00,0x7c,0x05,0x8b,0x1e,0x7b,0x00,0x4b,0x89,0x1e,0x6f,0x00};
    HMODULE u=GetModuleHandle("USER");
    FARPROC f=GetProcAddress(u,MAKEINTRESOURCE(16));
    SEGINFO code;
    const BYTE FAR *p;
    const WORD FAR *v;
    HGLOBAL block;
    DWORD bytes;
    WORD seg;
    POINT cursor;
    int ok=0;
    if(!f||LOWORD((DWORD)f)!=0x4d0c)return 0;
    p=codeLock(f,0x4d8b,&code);
    if(!p)return 0;
    if(eq(p+0x4d54,prefix,sizeof(prefix))&&eq(p+0x4d59,clamp,sizeof(clamp))){
        seg=p[0x4d57]+((WORD)p[0x4d58]<<8);
        v=dataLock(seg,&block,&bytes);
        if(v){
            GetCursorPos(&cursor);
            v=(const WORD FAR *)MAKELONG(0x006d,seg);
            if(bytes>=0x7d&&v[0]==(WORD)cursor.x&&v[1]==(WORD)cursor.y)
                ok=v[4]==0&&v[5]==0&&v[6]==(WORD)w&&v[7]==(WORD)h;
            GlobalUnlock(block);
        }
    }
    GlobalUnlock(code.h);
    return ok;
}
