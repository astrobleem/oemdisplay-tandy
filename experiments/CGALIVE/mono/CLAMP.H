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