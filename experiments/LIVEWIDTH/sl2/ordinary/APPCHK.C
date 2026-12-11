#define WINVER 0x0300
#include <windows.h>
/* Disposable real-mode guest only: observe the shell under test from a
   different task. No writable driver exports, GDI globals or OEM calls. */
static HWND self,panel,note,edit,start;
static HFILE logfd;
static int state, ticks, round, demand, home, noinput, nopaint, usebutton, usemenu, ok;
static int inkX[6], inkY[6], smallWidth, largeWidth;
static char expected[12], text[18], row[122];
static char upperchar[]="WIDE";
static void print(LPSTR s)
{
    if(logfd!=HFILE_ERROR){
        _lwrite(logfd,s,lstrlen(s)); _lclose(logfd);
        logfd=_lopen("C:\\APPCHK.LOG",OF_WRITE);
        if(logfd!=HFILE_ERROR)_llseek(logfd,0L,2);
    }
}
static void advance(int s)
{
    state=s;ticks=0;
    wsprintf(row,"PHASE step=%d state=%d width=%d\r\n",round,state,GetSystemMetrics(SM_CXSCREEN));print(row);
}
static void done(int pass)
{
    ok=pass;
    wsprintf(row,"RESULT pass=%d completed=%d state=%d width=%d\r\n",
             pass,round,state,GetSystemMetrics(SM_CXSCREEN));print(row);
    KillTimer(self,1);
    if(IsWindow(edit))SendMessage(edit,EM_SETMODIFY,FALSE,0L);
    if(IsWindow(note))PostMessage(note,WM_CLOSE,0,0L);
    if(IsWindow(panel))PostMessage(panel,WM_CLOSE,0,0L);
    PostQuitMessage(0);
}
static int widths(int w)
{
    RECT r; int same; HDC d=GetDC(0);
    if(!d)return 0;
    GetClientRect(GetDesktopWindow(),&r);
    same=GetDeviceCaps(d,HORZRES)==w && GetSystemMetrics(SM_CXSCREEN)==w &&
         r.right-r.left==w && GetDeviceCaps(d,VERTRES)==200 &&
         GetSystemMetrics(SM_CYSCREEN)==200 && r.bottom-r.top==200;
    ReleaseDC(0,d);return same;
}
static HWND childEdit(HWND p)
{
    HWND h;char name[24];
    for(h=GetWindow(p,GW_CHILD);h;h=GetWindow(h,GW_HWNDNEXT)){
        if(GetClassName(h,name,sizeof(name)) && !lstrcmpi(name,"Edit"))return h;
    }
    return 0;
}
static int readLine(void)
{
    int n;
    /* Win3.0's cross-task GetWindowText reports an empty caption for
       Notepad's multiline edit even when its document is nonempty. Use
       the documented edit-control messages, not the window title. */
    if(SendMessage(edit,EM_GETLINECOUNT,0,0L)!=1L)return -1;
    *(WORD*)text=sizeof(text)-1;
    n=(int)SendMessage(edit,EM_GETLINE,0,(LPARAM)(LPSTR)text);
    if(n<0 || (unsigned)n>=sizeof(text))return -1;
    text[n]=0;return n;
}
static int shellWidth(int width)
{
    RECT bar;
    if(!IsWindow(start))return 0;
    GetWindowRect(start,&bar);
    return !bar.left && bar.right==width && bar.top<200 && bar.bottom==200;
}
static unsigned menus(void)
{
    HWND h;char name[24];unsigned n=0;
    for(h=GetWindow(GetDesktopWindow(),GW_CHILD);h;h=GetWindow(h,GW_HWNDNEXT)){
        if(IsWindowVisible(h) && GetWindowTask(h)==GetWindowTask(start) &&
           GetClassName(h,name,sizeof(name)) && !lstrcmpi(name,"TSMenu"))n++;
    }
    return n;
}
static int menuKey(UINT key)
{
    return IsWindow(start) && PostMessage(start,WM_KEYDOWN,key,1L);
}
static int damageInk(void)
{
    HDC d;int x,y,n=0,bg=0,i;RECT r;DWORD color;
    if(!IsWindowVisible(edit) || GetUpdateRect(edit,&r,FALSE))return 0;
    d=GetDC(edit);if(!d)return 0;
    /* Use black text strictly. A stable cell with several text pixels
       and untouched white neighbours is required; a blank redraw fails. */
    for(y=0;y<22 && n<6;y++)for(x=0;x<32 && n<6;x++){
        color=GetPixel(d,x,y);
        if(color==0L && GetPixel(d,x+1,y)==0xffffffL){
           inkX[n]=x;inkY[n]=y;n++;
        }else if(color==0xffffffL)bg++;
    }
    if(n!=6 || !bg){
        if(ticks==4){wsprintf(row,"Ink not yet visible: edges=%d white=%d\r\n",n,bg);print(row);}
        ReleaseDC(edit,d);return 0;
    }
    for(i=0;i<n;i++)if(!PatBlt(d,inkX[i],inkY[i],1,1,WHITENESS) ||
                         GetPixel(d,inkX[i],inkY[i])!=0xffffffL){
        ReleaseDC(edit,d);return 0;
    }
    SetRect(&r,0,0,34,23);
    ReleaseDC(edit,d);
    if(!(nopaint && round==0))InvalidateRect(edit,&r,TRUE); /* Notepad's own message loop */
    return 1;
}
static int inkRestored(void)
{
    RECT pending;HDC d;int i,pass;
    if(GetUpdateRect(edit,&pending,FALSE))return 0;
    d=GetDC(edit);if(!d)return 0;
    for(i=0;i<6 && GetPixel(d,inkX[i],inkY[i])==0L &&
                      GetPixel(d,inkX[i]+1,inkY[i])==0xffffffL;i++){}
    pass=i==6;ReleaseDC(edit,d);return pass;
}
LONG FAR PASCAL Witness(HWND h,UINT m,WPARAM w,LPARAM l)
{
    if(m!=WM_TIMER || w!=1)return DefWindowProc(h,m,w,l);
    if(++ticks>32){print("Timed out without independent evidence\r\n");done(0);return 0;}
    switch(state){
    case 0:
        panel=FindWindow("ViewQaPanel",NULL);
        note=FindWindow("Notepad",NULL);
        if(!note || !(edit=childEdit(note)))break;
        if(usemenu){
            start=FindWindow("TandyStart",NULL);
            if(!start)break;
            if(panel){done(0);break;}
        }else if(!panel)break;
        home=GetSystemMetrics(SM_CXSCREEN);
        if((home!=smallWidth && home!=largeWidth) || !widths(home) || readLine()!=0){done(0);break;}
        demand=home;advance(1);break;
    case 1:
        if(ticks<8)break;
        if(round>=2){done(demand==home && widths(home) && (!usemenu || shellWidth(home)));break;}
        if(usemenu){
            if(FindWindow("ViewQaPanel",NULL))break;
            SetActiveWindow(start);SetFocus(start);
            if(!menuKey(VK_F10)){done(0);break;}advance(5);break;
        }
    case 8:
        if(usemenu){
            panel=FindWindow("ViewQaPanel","Tandy Width");
            if(!panel || menus()!=0)break;
            if(!shellWidth(demand)){done(0);break;}
            wsprintf(row,"SHELL route=Start/Settings/Display/Resolution width=%d\r\n",demand);print(row);
        }
        demand=demand==largeWidth?smallWidth:largeWidth;
        SetActiveWindow(panel);
        if(usebutton){
            HWND btn=GetDlgItem(panel,210); RECT box;
            /* Queue the normal Windows BUTTON events. Never call the
               controller's WM_COMMAND or switch function from the test. */
            if(!btn || !IsWindowVisible(btn) || !IsWindowEnabled(btn)){done(0);break;}
            SetFocus(btn);GetClientRect(btn,&box);
            if(box.right<3 || box.bottom<3 ||
               !PostMessage(btn,WM_LBUTTONDOWN,MK_LBUTTON,MAKELONG(2,2)) ||
               !PostMessage(btn,WM_LBUTTONUP,0,MAKELONG(2,2))){done(0);break;}
            print("REQUEST via=button\r\n");
        }else{
            SetFocus(panel);
            if(!PostMessage(panel,WM_KEYDOWN,VK_F5,1L)){done(0);break;}
            print("REQUEST via=F5\r\n");
        }
        advance(2);break;
    case 5:
        if(menus()!=1)break;
        if(!menuKey('E')){done(0);break;}advance(6);break;
    case 6:
        if(menus()!=2)break;
        if(!menuKey('Y')){done(0);break;}advance(7);break;
    case 7:
        if(menus()!=3)break;
        if(!menuKey('R')){done(0);break;}advance(8);break;
    case 2:
        if(!widths(demand))break;
        if(*(volatile BYTE FAR *)0x00400049L!=(BYTE)(demand==320?9:10)){done(0);break;}
        if(!IsWindow(note)||!IsWindow(edit)){done(0);break;}
        ShowWindow(note,SW_SHOWMAXIMIZED);SetActiveWindow(note);SetFocus(edit);
        if(round && (readLine()!=round ||
                     lstrcmp(text,expected))){done(0);break;}
        expected[round]=upperchar[round];expected[round+1]=0;
        if(!(noinput && round==0) && !PostMessage(edit,WM_CHAR,upperchar[round],1L)){done(0);break;}
        advance(3);break;
    case 3:
        if(readLine()!=round+1 || lstrcmp(text,expected)){
            if(ticks==4){wsprintf(row,"Input pending: len=%d first=%u expected=%u\r\n",
                readLine(),(unsigned)(BYTE)text[0],(unsigned)(BYTE)expected[0]);print(row);}
            break;
        }
        if(!damageInk())break;
        advance(4);break;
    case 4:
        if(!inkRestored())break;
        {
         HDC probeDC=GetDC(0);POINT a,b;
         GetCursorPos(&a);SetCursorPos(demand-13,160);GetCursorPos(&b);
         SetCursorPos(a.x,a.y);
         if(!probeDC||b.x!=demand-13||b.y!=160||
           GetDeviceCaps(probeDC,NUMCOLORS)!=16||!PtVisible(probeDC,demand-1,199)||
           PtVisible(probeDC,demand,199)){if(probeDC)ReleaseDC(0,probeDC);done(0);break;}
         ReleaseDC(0,probeDC);
        }
        if(!widths(demand)){done(0);break;}
        wsprintf(row,"APPACK width=%d note=%04x edit=%04x text=%s ink=6\r\n",
                 demand,(WORD)note,(WORD)edit,(LPSTR)expected);print(row);
        ++round;
        if(usemenu){
            if(!PostMessage(panel,WM_CLOSE,0,0L)){done(0);break;}
            panel=0;
        }
        advance(1);break;
    }
    return 0;
}
int PASCAL WinMain(HINSTANCE ins,HINSTANCE prev,LPSTR cmd,int show)
{
    WNDCLASS c;MSG msg;UINT p,n;HFILE permit;char tag[19];
    if(prev)return 1;
    permit=_lopen("C:\\APPCHK.TAG",OF_READ);
    if(permit==HFILE_ERROR)return 1;
    if(_lread(permit,tag,18)!=18 || _lclose(permit)==HFILE_ERROR)return 1;
    tag[18]=0;if(lstrcmp(tag,"DISPOSABLE APPTEST"))return 1;
    smallWidth=GetPrivateProfileInt("Witness","Narrow",160,"C:\\APPCHK.INI");
    largeWidth=GetPrivateProfileInt("Witness","Wide",320,"C:\\APPCHK.INI");
    if(!((smallWidth==160 && largeWidth==320) || (smallWidth==320 && largeWidth==640)))return 1;
    noinput=!lstrcmpi(cmd,"/NOINPUT");nopaint=!lstrcmpi(cmd,"/NOPAINT");
    usemenu=GetPrivateProfileInt("Witness","StartMenu",0,"C:\\APPCHK.INI")!=0;
    usebutton=usemenu || !lstrcmpi(cmd,"/BUTTON");
    logfd=_lcreat("C:\\APPCHK.LOG",0);if(logfd==HFILE_ERROR)return 1;
    c.style=0;c.lpfnWndProc=Witness;c.cbClsExtra=c.cbWndExtra=0;c.hInstance=ins;
    c.hIcon=0;c.hCursor=0;c.hbrBackground=0;c.lpszMenuName=0;c.lpszClassName="LiveAppWitness";
    if(!RegisterClass(&c))return 1;
    self=CreateWindow("LiveAppWitness","",WS_POPUP,0,0,1,1,0,0,ins,0);
    if(!self)return 1;
    n=WinExec("NOTEPAD.EXE",SW_SHOWNORMAL);
    p=usemenu?0:WinExec("C:\\WINVIEW.EXE /KEEP",SW_SHOWNORMAL);
    wsprintf(row,"START notepad=%u panel=%u veto=%d menu=%u\r\n",n,p,noinput,usemenu);print(row);
    if(n>32 && (usemenu || p>32) && SetTimer(self,1,180,0))while(GetMessage(&msg,0,0,0)){
        TranslateMessage(&msg);DispatchMessage(&msg);
    }
    DestroyWindow(self);if(logfd!=HFILE_ERROR)_lclose(logfd);
    ExitWindows(0L,0);return ok?0:1;
}
