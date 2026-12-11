long FAR PASCAL TestWnd(HWND h,UINT m,WPARAM w,LPARAM l){return DefWindowProc(h,m,w,l);}
static HWND make(int x,int y,int w,int h){
    return CreateWindow("ApertureAdmission","Admission window",WS_OVERLAPPEDWINDOW,
                        x,y,w,h,0,0,instance,0);
}
typedef WORD (FAR PASCAL *ObProbe)(WORD);
typedef WORD (FAR PASCAL *ObView)(WORD,WORD);
static ObProbe probe;
static ObView view;
static int pan(int x,int y,int w,int h){
    return view(x,y)&&probe(0)==w&&probe(1)==h&&probe(2)==x&&probe(3)==y;
}
int PASCAL WinMain(HINSTANCE h,HINSTANCE old,LPSTR cmd,int show){
    int w,ht,views,wrong;
    RECT desk,box,normal,hiddenBox;
    HDC dc;
    HWND inside,outside;
    FARPROC named,ordinal;
    ReadPlacement r;
    WNDCLASS cls;
    instance=h;
    if(old||GetWinFlags()&WF_PMODE)return 1;
    w=GetPrivateProfileInt("Test","Width",0,"C:\\P1WIN.INI");ht=(w==160?200:240);
    logf=_lcreat("C:\\CPLAY.LOG",0);
    if(logf==HFILE_ERROR)return 2;
    if(!((w==160&&ht==200)||(w==320&&ht==240))){line("PASS",0);goto quit;}
    line("WIDTH",w);line("HEIGHT",ht);
    wrong=(ht==200?240:200);
    probe=(ObProbe)GetProcAddress(GetModuleHandle("DISPLAY"),"LAYOUTPROBE");
    view=(ObView)GetProcAddress(GetModuleHandle("DISPLAY"),"PC1VIEW");
    need("PROFILE_ID",probe&&view&&probe(6)==0x5031&&probe(0)==w&&probe(1)==ht);
    if(!good)goto quit;
    dc=GetDC(0);
    if(!dc){line("PASS",0);goto quit;}
    GetClientRect(GetDesktopWindow(),&desk);GetClipBox(dc,&box);
    need("DESKTOP",dims(&desk,w,ht)&&dims(&box,w,ht));
    need("REAL_SYSTEM_FONT",font(dc,ht));
    need("GDI",gdiCache(dc,w,ht,0));
    need("GDI_WRONG_HEIGHT_REFUSED",!gdiCache(dc,w,wrong,0));
    need("USER",userCache(w,ht,0));
    need("USER_WRONG_HEIGHT_REFUSED",!userCache(w,wrong,0));
    views=w==320;
    if(views){
        need("PAN_NONZERO",pan(7,13,w,ht));
        need("NONZERO_GDI",gdiCache(dc,w,ht,0));
        need("NONZERO_USER",userCache(w,ht,0));
        need("PAN_HOME",pan(0,0,w,ht));
    }
    ReleaseDC(0,dc);
    memset(&cls,0,sizeof(cls));cls.lpfnWndProc=TestWnd;cls.hInstance=h;cls.lpszClassName="ApertureAdmission";
    if(!RegisterClass(&cls)){line("PASS",0);goto quit;}
    inside=make(15,40,120,65);outside=make(20,160,102,75);
    if(!inside||!outside){line("PASS",0);goto quit;}
    ShowWindow(inside,SW_SHOW);ShowWindow(outside,SW_SHOW);
    GetWindowRect(inside,&normal);
    need("NORMAL_FITS",normal.left==15&&normal.top==40&&fits(&normal,160,200));
    GetWindowRect(outside,&normal);
    observeRect("HEIGHT_ONLY_RECT",&normal);
    need("HEIGHT_ALONE_REFUSED",normal.left>=0&&normal.right<=160&&normal.top==160&&normal.bottom>200&&!fits(&normal,160,200));
    named=GetProcAddress(GetModuleHandle("USER"),"GETINTERNALWINDOWPOS");
    ordinal=GetProcAddress(GetModuleHandle("USER"),MAKEINTRESOURCE(460));
    need("PLACE_IDENTITY",named&&named==ordinal);
    if(named&&named==ordinal){
        r=(ReadPlacement)named;
        ShowWindow(outside,SW_SHOWMAXIMIZED);ShowWindow(outside,SW_HIDE);
        need("HIDDEN_MAXIMIZED",!IsWindowVisible(outside)&&IsZoomed(outside));
        need("HIDDEN_RESTORE_REFUSED",r(outside,&hiddenBox,0)==SW_SHOWMAXIMIZED&&
           EqualRect(&hiddenBox,&normal)&&!fits(&hiddenBox,160,200));
        ShowWindow(outside,SW_SHOWNORMAL);
        SetWindowPos(outside,0,20,110,102,75,SWP_NOACTIVATE|SWP_NOZORDER);
        GetWindowRect(outside,&normal);
        ShowWindow(outside,SW_SHOWMAXIMIZED);ShowWindow(outside,SW_HIDE);
        wrong=r(outside,&hiddenBox,0);
        observeRect("HIDDEN_TEST_NORMAL",&normal);observeRect("HIDDEN_TEST_SAVED",&hiddenBox);
        need("HIDDEN_SAFE_ACCEPTED",wrong==SW_SHOWMAXIMIZED&&
           EqualRect(&hiddenBox,&normal)&&fits(&hiddenBox,160,200));
    }
    DestroyWindow(outside);DestroyWindow(inside);
    line("PASS",good);
quit:
    _lclose(logf);
    ExitWindows(0,0);
    return 0;
}
