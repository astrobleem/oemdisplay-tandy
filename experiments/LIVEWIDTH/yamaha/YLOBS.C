/* Repository-owned, read-only Windows 3.0 viewport layout witness. */
int PASCAL WinMain(HINSTANCE h,HINSTANCE old,LPSTR cmd,int show){
    int w,ht;
    HDC dc;
    DCLOOK lookmap;
    RECT r;
    TEXTMETRIC m;
    LOCKMAP map;
    if(old||GetWinFlags()&WF_PMODE)return 1;
    w=GetPrivateProfileInt("Fixture","Width",0,"C:\\YAMTEST.INI");
    if(w!=160&&w!=320)return 2;
    ht=w==160?200:400;
    logf=_lcreat("C:\\YAMTEST.LOG",0);
    if(logf==HFILE_ERROR)return 3;
    dc=GetDC(0);
    memset(&map,0,sizeof(map));
    need("ONLY_TEST_SHELL",!GetModuleHandle("PROGMAN")&&!GetModuleHandle("TSHELL"));
    need("NATIVE",*(const WORD FAR*)0x00400013UL==640&&*(const BYTE FAR*)0x00400049UL==4&&
        *(const WORD FAR*)0x00400063UL==0x03d4);
    if(dc){
        GetClientRect(GetDesktopWindow(),&r);
        need("DESKTOP",dims(&r,w,ht)&&GetSystemMetrics(SM_CXSCREEN)==w&&GetSystemMetrics(SM_CYSCREEN)==ht);
        need("GDI_STOCK",gdiCache(dc,w,ht,&map));
        need("USER_STOCK",userCache(w,ht,&map));
        need("DC_STOCK",look(dc,&lookmap)&&clean(&lookmap)&&dims(&lookmap.box,w,ht)&&!lookmap.savedVis);
        need("FONT",GetTextMetrics(dc,&m)!=0);
        need("CURSOR_BOUNDS",cursorBounds(w,ht));
        if(good){
            observe("FONT_H",m.tmHeight);observe("FONT_ASC",m.tmAscent);
            observe("CAPS_W",map.caps[2]);observe("CAPS_H",map.caps[3]);
            observe("USER_FULLSCREEN_X_DIFF",w-map.ud[0x00ba/2]);
            observe("USER_FULLSCREEN_Y_DIFF",ht-map.ud[0x00bc/2]);
            observe("USER_VIEW_ALIASES",lookmap.vis==map.screen);
            observe("USER_VIEW_EQUAL",EqualRgn((HRGN)lookmap.vis,map.screen));
        }
        if(map.us)GlobalUnlock(map.us);
        if(map.gd)GlobalUnlock(map.gd);
        ReleaseDC(0,dc);
    }else need("HELD",0);
    line("PASS",good);_lclose(logf);ExitWindows(0,0);return 0;
}
