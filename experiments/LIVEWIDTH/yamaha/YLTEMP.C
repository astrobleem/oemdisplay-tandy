/* Disposable owned shell. Refuse unknown windows or modified contexts.
 * No claim is made that USER's observed cache enumerates arbitrary GDI
 * display contexts. Do not add this transaction to a general user shell.
 */
typedef WORD (FAR PASCAL *Shape)(WORD,WORD,WORD,WORD);
typedef int (FAR PASCAL *Visible)(HDC,HRGN);
#define YAM_FONT_H 8
#define YAM_FONT_ASC 7
#define YAM_FULL_DX 0
#define YAM_FULL_DY 16
static HDC screenDC;
static Shape changeShape;
static Ready ready;
static Visible selectVis;
static ReadPlacement place;
static HWND inside,outside,edit;
static int w0,h0,x0,y0,screenFont,fullDx,fullDy;

static long FAR PASCAL TestWnd(HWND w,UINT m,WPARAM a,LPARAM b){return DefWindowProc(w,m,a,b);}
static int checkWindow(HWND w,int own,int x,int y){
    RECT r;
    WORD show;
    if(w==GetDesktopWindow())return 1;
    if(!IsWindow(w))return 0;
    if(!own&&!IsWindowVisible(w)&&!IsZoomed(w)&&!IsIconic(w))return 1;
    if(GetWindowTask(w)!=GetCurrentTask())return 0;
    if(IsZoomed(w)||IsIconic(w)){
        show=place(w,&r,0);
        if(show!=SW_SHOWMAXIMIZED&&show!=SW_SHOWMINIMIZED)return 0;
    }else GetWindowRect(w,&r);
    return fits(&r,x,y);
}
static int placements(int w,int h){
    HWND current,after;
    unsigned n=0;
    if(!inside||!checkWindow(inside,1,w,h))return 0;
    if(outside&&!checkWindow(outside,1,w,h))return 0;
    for(current=GetTopWindow(0);current;current=after){
        if(++n>64||!checkWindow(current,0,w,h))return 0;
        after=GetWindow(current,GW_HWNDNEXT);
        if(after==current)return 0;
    }
    return 1;
}
static void unlock(LOCKMAP *m){
    if(m->us)GlobalUnlock(m->us);
    if(m->gd)GlobalUnlock(m->gd);
    memset(m,0,sizeof(*m));
}
static int metric(int w,int h){
    RECT desk,r;
    TEXTMETRIC tm;
    GetClientRect(GetDesktopWindow(),&desk);
    return dims(&desk,w,h)&&GetClipBox(screenDC,&r)==SIMPLEREGION&&dims(&r,w,h)&&
        PtVisible(screenDC,w-1,h-1)&&!PtVisible(screenDC,w,h-1)&&!PtVisible(screenDC,w-1,h)&&
        GetDeviceCaps(screenDC,HORZSIZE)==(w==160?240:480)&&
        GetDeviceCaps(screenDC,VERTSIZE)==(h==200?180:360)&&
        GetSystemMetrics(SM_CXSCREEN)==w&&GetSystemMetrics(SM_CYSCREEN)==h&&
        GetSystemMetrics(SM_CXFULLSCREEN)==w-fullDx&&GetSystemMetrics(SM_CYFULLSCREEN)==h-fullDy&&
        GetTextMetrics(screenDC,&tm)&&tm.tmHeight==screenFont&&cursorBounds(w,h);
}
static int pan(int move,int w,int h,int x,int y){
    int in[2],out[6];
    in[0]=move?x:-1;in[1]=move?y:0;
    return Escape(screenDC,0x5860,sizeof(in),(LPSTR)in,(LPSTR)out)>0&&
        out[0]==x&&out[1]==y&&out[2]==160&&out[3]==200&&out[4]==w&&out[5]==h;
}
static int refusePan(void){
    int in[2],out[6];in[0]=160;in[1]=200;
    return Escape(screenDC,0x5860,sizeof(in),(LPSTR)in,(LPSTR)out)==0;
}
static unsigned pixel(unsigned x,unsigned y){
    WORD off=((y&1)<<13)+(y>>1)*80+(x>>1);
    BYTE value=*(const volatile BYTE FAR *)(0xb8000000UL+(DWORD)off);
    return x&1?value&15:value>>4;
}
static int dump(char *name){
    HFILE f=_lcreat(name,0);UINT result;
    if(f==HFILE_ERROR)return 0;
    result=_lwrite(f,(void FAR*)0xb8000000UL,16384);
    _lclose(f);return result==16384;
}
static int cursorTest(int x,int y,int forced){
    HCURSOR arrow=LoadCursor(0,IDC_ARROW);
    POINT prev,now;
    int ok;
    GetCursorPos(&prev);
    if(!arrow||!dump(forced?"C:\\FOR0.BIN":"C:\\CUR0.BIN"))return 0;
    SetCursorPos(x+20,y+21);SetCursor(arrow);ShowCursor(TRUE);
    GetCursorPos(&now);
    if(now.x!=x+20||now.y!=y+21){observe("BAD_CURSOR_X",now.x);observe("BAD_CURSOR_Y",now.y);}
    ok=dump(forced?"C:\\FOR1.BIN":"C:\\CUR1.BIN");
    ShowCursor(FALSE);SetCursorPos(prev.x,prev.y);
    return dump(forced?"C:\\FOR2.BIN":"C:\\CUR2.BIN")&&ok&&now.x==x+20&&now.y==y+21;
}
static int mapFont(const LOCKMAP *m,int w,int h){
    return m->ud[0x00ba/2]==w-fullDx&&m->ud[0x00bc/2]==h-fullDy;
}
static int admission(LOCKMAP *m,int w,int h,int newW,int newH){
    DCLOOK dc;
    memset(m,0,sizeof(*m));
    if(!((w==160&&h==200&&newW==320&&newH==400)||(w==320&&h==400&&newW==160&&newH==200)))
        return -1;
    if(!metric(w,h)||!look(screenDC,&dc)||!clean(&dc)||!dims(&dc.box,w,h))return -2;
    if(!placements(newW,newH))return -3;
    if(ready()!=0xb800U||!gdiCache(screenDC,w,h,m)||!userCache(w,h,m)||!mapFont(m,w,h)){
        unlock(m);return -4;
    }
    if(!placements(newW,newH)||!look(screenDC,&dc)||!clean(&dc)||!EqualRgn((HRGN)dc.vis,m->screen)){
        unlock(m);return -2;
    }
    return 1;
}
static int deny(int w,int h,int neww,int newh){
    LOCKMAP map;
    int result=admission(&map,w,h,neww,newh);
    if(result==1)unlock(&map);
    return result;
}
static int change(LOCKMAP *m,int w,int h,int x,int y){
    RECT box;
    WORD FAR *u=m->ud;
    WORD FAR *g=m->caps;
    if(!u||!g||!m->screen||!selectVis||changeShape(w,h,x,y)!=1)return 0;
    g[2]=(w==160?240:480);g[3]=(h==200?180:360);g[4]=w;g[5]=h;
    u[0x009a/2]=w;u[0x009c/2]=h;
    u[0x00ba/2]=w-fullDx;u[0x00bc/2]=h-fullDy;
    u[0x0a10/2]=w;u[0x0a1a/2]=h;
    u[0x0826/2]=w+2*m->fx;u[0x0828/2]=h+2*m->fy;
    u[0x0832/2]=w+2*m->fx;u[0x0834/2]=h+2*m->fy;
    u[0x083e/2]=w;u[0x0840/2]=h;
    SetRectRgn(m->screen,0,0,w,h);
    if(GetRgnBox(m->screen,&box)!=SIMPLEREGION||!dims(&box,w,h)||!selectVis(screenDC,m->screen))return 0;
    SetWindowPos(GetDesktopWindow(),0,0,0,w,h,SWP_NOMOVE|SWP_NOACTIVATE|SWP_NOZORDER);
    /* Rebuild the separately cached default pointer bounds through USER.
     * Admission only accepts the existing stock/default live rectangle. */
    ClipCursor(0);
    return cursorBounds(w,h);
}
static int validate(int w,int h,int x,int y){
    HDC fresh;
    RECT box;
    int ok;
    DCLOOK dc;
    if(!metric(w,h)||!look(screenDC,&dc)||!clean(&dc)||!dims(&dc.box,w,h)){
        GetClipBox(screenDC,&box);observeRect("BAD_HELD",&box);
        GetClientRect(GetDesktopWindow(),&box);observeRect("BAD_DESKTOP",&box);
        observe("BAD_FULL_X",GetSystemMetrics(SM_CXFULLSCREEN));
        observe("BAD_FULL_Y",GetSystemMetrics(SM_CYFULLSCREEN));
        return 0;
    }
    ok=ready()==0xb800U&&pan(0,w,h,x,y)&&gdiCache(screenDC,w,h,0)&&userCache(w,h,0);
    if(!ok){observe("INTERNAL_DISAGREES",1);return 0;}
    fresh=GetDC(0);
    if(!fresh)return 0;
    ok=gdiCache(fresh,w,h,0)&&GetClipBox(fresh,&box)==SIMPLEREGION&&dims(&box,w,h)&&
        PtVisible(fresh,w-1,h-1)&&!PtVisible(fresh,w,h-1)&&!PtVisible(fresh,w-1,h);
    ReleaseDC(0,fresh);return ok;
}
static int sameEdit(void){
    char text[20];
    return IsWindow(inside)&&IsWindowVisible(inside)&&edit&&IsWindow(edit)&&
        GetWindowText(edit,text,sizeof(text))==15&&!lstrcmp(text,"same Yam edit!!");
}
static int trial(int force){
    LOCKMAP m;
    COLORREF red=RGB(255,0,0),white=RGB(255,255,255),blue=RGB(0,0,255);
    int w=w0==160?320:160,h=w0==160?400:200,x=w==320?160:0,y=w==320?200:0;
    int target,ink=0,cursor=0,base,status=0;
    POINT initial,restored;
    if(admission(&m,w0,h0,w,h)!=1)return 0;
    GetCursorPos(&initial);
    target=change(&m,w,h,x,y)&&validate(w,h,x,y)&&sameEdit();
    if(target){
        if(w==160){
            ink=GetPixel(screenDC,159,199)==red&&GetPixel(screenDC,160,199)==0xffffffffUL&&
                GetPixel(screenDC,159,200)==0xffffffffUL&&refusePan()&&pixel(159,199)==12&&
                SetPixel(screenDC,159,199,white)==white&&pixel(159,199)==15;
            SetPixel(screenDC,159,199,red);
        }else{
            ink=SetPixel(screenDC,160,200,blue)==blue&&GetPixel(screenDC,160,200)==blue&&pixel(0,0)==9&&
                SetPixel(screenDC,165,205,white)==white&&GetPixel(screenDC,165,205)==white&&pixel(5,5)==15;
        }
        cursor=cursorTest(x,y,force);
    }
    need(force?"FORCED_REACHED_TARGET":"REACHED_TARGET",target&&ink);
    need(force?"FORCED_TARGET_CURSOR":"TARGET_CURSOR",cursor);
    if(target&&ink&&cursor){
        /* Inject a rejected height receipt after the real target has
         * published, while still owning both locked descriptors. */
        if(force){
            if(!metric(w,h0)){need("FORCED_POST_TARGET_FAILURE",1);status=-5;}
            else need("FORCED_POST_TARGET_FAILURE",0);
        }else status=1;
    }
    base=change(&m,w0,h0,x0,y0)&&validate(w0,h0,x0,y0)&&sameEdit();
    SetCursorPos(initial.x,initial.y);GetCursorPos(&restored);
    base=base&&restored.x==initial.x&&restored.y==initial.y;
    unlock(&m);
    need(force?"ROLLBACK_RESTORED":"RETURN_RESTORED",base&&GetPixel(screenDC,159,199)==red&&
        (w0==160?pixel(159,199)==12:pixel(0,0)==9));
    return base?status:0;
}
static HWND window(HINSTANCE h,int x,int y,int w,int ht){
    return CreateWindow("YamTrial","Yamaha fixture",WS_OVERLAPPEDWINDOW,x,y,w,ht,0,0,h,0);
}
int PASCAL WinMain(HINSTANCE h,HINSTANCE prev,LPSTR cmd,int show){
    HMODULE driver,user,gdi;
    FARPROC n,o;
    WNDCLASS cls;
    HRGN appClip=0,raw=0,hole=0;
    LOCKMAP rawRestore;
    DCLOOK hold;
    RECT box;
    TEXTMETRIC tm;
    int neww,newh,s1,s2,depth,result;
    COLORREF red=RGB(255,0,0),blue=RGB(0,0,255);
    if(prev||GetWinFlags()&WF_PMODE)return 1;
    logf=_lcreat("C:\\YAMTEST.LOG",0);
    if(logf==HFILE_ERROR)return 2;
    need("OWNED_SHELL",!GetModuleHandle("PROGMAN")&&!GetModuleHandle("TSHELL"));
    driver=GetModuleHandle("DISPLAY");user=GetModuleHandle("USER");gdi=GetModuleHandle("GDI");
    ready=(Ready)GetProcAddress(driver,MAKEINTRESOURCE(516));
    changeShape=(Shape)GetProcAddress(driver,MAKEINTRESOURCE(517));
    n=GetProcAddress(gdi,"SELECTVISRGN");o=GetProcAddress(gdi,MAKEINTRESOURCE(105));
    selectVis=n&&n==o?(Visible)n:0;
    n=GetProcAddress(user,"GETINTERNALWINDOWPOS");o=GetProcAddress(user,MAKEINTRESOURCE(460));
    place=n&&n==o?(ReadPlacement)n:0;
    need("IDENTITY",ready&&changeShape&&selectVis&&place&&ready()==0xb800U);
    if(!good)goto done;
    w0=GetPrivateProfileInt("Fixture","Width",0,"C:\\YAMTEST.INI");
    need("PROFILE",w0==160||w0==320);
    if(!good)goto done;
    h0=w0==160?200:400;
    neww=w0==160?320:160;newh=w0==160?400:200;
    x0=w0==160?0:160;y0=w0==160?0:200;
    screenDC=GetDC(0);
    if(!screenDC){good=0;goto done;}
    need("NATIVE_B800",*(const WORD FAR*)0x00400013UL==640&&*(const BYTE FAR*)0x00400049UL==4&&
         *(const WORD FAR*)0x00400063UL==0x03d4);
    need("FONT_PRESENT",GetTextMetrics(screenDC,&tm)!=0);
    if(!good)goto release;
    screenFont=tm.tmHeight;
    fullDx=w0-GetSystemMetrics(SM_CXFULLSCREEN);fullDy=h0-GetSystemMetrics(SM_CYFULLSCREEN);
    need("EXACT_FONT_METRICS",screenFont==YAM_FONT_H&&tm.tmAscent==YAM_FONT_ASC&&fullDx==YAM_FULL_DX&&fullDy==YAM_FULL_DY);
    need("BOOT_SHAPE",validate(w0,h0,0,0));
    if(!good)goto release;
    need("BAD_PAIR_REFUSED",changeShape(160,400,0,0)==0&&validate(w0,h0,0,0));
    need("BAD_ORIGIN_REFUSED",changeShape(320,400,159,200)==0&&validate(w0,h0,0,0));
    memset(&cls,0,sizeof(cls));cls.lpfnWndProc=TestWnd;cls.hInstance=h;cls.lpszClassName="YamTrial";
    if(!RegisterClass(&cls)){good=0;goto release;}
    inside=window(h,14,45,110,64);
    if(!inside){good=0;goto release;}
    edit=CreateWindow("Edit","same Yam edit!!",WS_CHILD|WS_VISIBLE|WS_BORDER,5,8,88,16,inside,(HMENU)1,h,0);
    ShowWindow(inside,SW_SHOW);
    need("OWNED_EDIT",sameEdit());
    if(w0==320){
        outside=window(h,20,155,125,70);
        if(!outside){good=0;goto release;}
        ShowWindow(outside,SW_SHOW);GetWindowRect(outside,&box);
        need("HEIGHT_ONLY_REFUSED",box.right<=160&&box.bottom>200&&deny(w0,h0,neww,newh)==-3);
        SetWindowPos(outside,0,80,100,110,66,SWP_NOACTIVATE|SWP_NOZORDER);
        GetWindowRect(outside,&box);
        need("WIDTH_ONLY_REFUSED",box.right>160&&box.bottom<=200&&deny(w0,h0,neww,newh)==-3);
        ShowWindow(outside,SW_SHOWMAXIMIZED);ShowWindow(outside,SW_HIDE);
        s1=place(outside,&box,0);observeRect("HIDDEN_FIXTURE",&box);
        need("HIDDEN_RESTORE_REFUSED",s1==SW_SHOWMAXIMIZED&&!IsWindowVisible(outside)&&IsZoomed(outside)&&box.right>160&&
             deny(w0,h0,neww,newh)==-3);
        DestroyWindow(outside);outside=0;
    }
    SetRect(&box,0,0,70,75);
    ClipCursor(&box);
    need("CUSTOM_CURSOR_REFUSED",cursorBounds(70,75)&&deny(w0,h0,neww,newh)==-2&&cursorBounds(70,75));
    ClipCursor(0);
    need("CUSTOM_CURSOR_KEPT",validate(w0,h0,0,0));
    appClip=CreateRectRgn(0,0,w0,h0);
    if(!appClip){good=0;goto release;}
    SelectClipRgn(screenDC,appClip);
    need("APP_CLIP_REFUSED",deny(w0,h0,neww,newh)==-2&&metric(w0,h0)&&look(screenDC,&hold)&&hold.app&&!clean(&hold));
    SelectClipRgn(screenDC,0);DeleteObject(appClip);appClip=0;
    s1=SaveDC(screenDC);s2=s1?SaveDC(screenDC):0;
    if(!s1||!s2){if(s1)RestoreDC(screenDC,s1);good=0;goto release;}
    need("SAVED_DC_REFUSED",deny(w0,h0,neww,newh)==-2&&look(screenDC,&hold)&&hold.level==3&&hold.link);
    need("SAVED_DC_KEPT",RestoreDC(screenDC,s1)&&validate(w0,h0,0,0));
    memset(&rawRestore,0,sizeof(rawRestore));
    raw=CreateRectRgn(0,0,w0,h0);hole=CreateRectRgn(13,17,32,34);
    if(!raw||!hole||CombineRgn(raw,raw,hole,RGN_DIFF)!=COMPLEXREGION||!userCache(w0,h0,&rawRestore)){good=0;goto release;}
    need("RAW_HOLE_REFUSED",selectVis(screenDC,raw)&&!PtVisible(screenDC,16,20)&&
        deny(w0,h0,neww,newh)==-2&&!PtVisible(screenDC,16,20));
    need("RAW_HOLE_KEPT",selectVis(screenDC,rawRestore.screen)&&PtVisible(screenDC,16,20)&&validate(w0,h0,0,0));
    unlock(&rawRestore);DeleteObject(raw);DeleteObject(hole);raw=hole=0;
    depth=ShowCursor(FALSE);
    while(depth>=0)depth=ShowCursor(FALSE);
    while(depth<-1)depth=ShowCursor(TRUE);
    need("WATCH_HOME",SetPixel(screenDC,159,199,red)==red&&pixel(159,199)==12);
    if(w0==320){
        need("WATCH_FAR",SetPixel(screenDC,160,200,blue)==blue&&pan(1,320,400,160,200)&&pixel(0,0)==9);
    }
    need("RAW_BEFORE",dump("C:\\BASE0.BIN"));
    result=trial(0);
    need("ROUND_TRIP",result==1);
    if(result!=1)goto release;
    need("RAW_AFTER_NORMAL",dump("C:\\BASE1.BIN"));
    need("FORCED_ERROR",trial(1)==-5);
    need("RAW_AFTER_FORCED",dump("C:\\BASE2.BIN"));
    need("PREEXISTING_WINDOW",sameEdit());
release:
    if(outside)DestroyWindow(outside);
    if(inside)DestroyWindow(inside);
    if(appClip)DeleteObject(appClip);
    if(raw)DeleteObject(raw);
    if(hole)DeleteObject(hole);
    ReleaseDC(0,screenDC);
done:
    line("PASS",good);_lclose(logf);ExitWindows(0,0);return 0;
}
