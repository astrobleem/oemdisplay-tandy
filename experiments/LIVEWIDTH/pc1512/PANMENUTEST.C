static unsigned menus(void)
{
 HWND h;char n[24];unsigned i=0;
 for(h=GetWindow(GetDesktopWindow(),GW_CHILD);h;h=GetWindow(h,GW_HWNDNEXT))
   if(IsWindowVisible(h) && GetWindowTask(h)==GetWindowTask(tstart) &&
      GetClassName(h,n,sizeof(n)) && !lstrcmpi(n,"TSMenu"))i++;
 return i;
}
static int menuKey(UINT key)
{
    return IsWindow(tstart) && PostMessage(tstart,WM_KEYDOWN,key,1L);
}
static int panelButton(int id)
{
    HWND h;RECT r;POINT p;
    if(!(h=GetDlgItem(panwin,id))||!IsWindowVisible(h)||!IsWindowEnabled(h))return 0;
    GetWindowRect(h,&r);
    SetActiveWindow(panwin);SetFocus(h);
    SetCursorPos(r.left+4,r.top+4);
    GetCursorPos(&p);
    if(WindowFromPoint(p)!=h)return 0;
    arrowFrom=p.x;arrowTo=p.x+(id==502?320:id==501?-320:0);arrowY=p.y;
    return PostMessage(h,WM_LBUTTONDOWN,MK_LBUTTON,MAKELONG(4,4)) &&
           PostMessage(h,WM_LBUTTONUP,0,MAKELONG(4,4));
}
static int panelGeometry(int x)
{
 RECT r;POINT p;HWND w=FindWindow("P15PanPanel",NULL);
 if(x==640)return !w;
 if(!w||!IsWindowVisible(w))return 0;
 GetWindowRect(w,&r);
 if(r.left!=x+8||
    r.right>x+320||r.top<0||r.bottom>200||
    IsWindowEnabled(GetDlgItem(w,501))!=(x!=0) ||
    IsWindowEnabled(GetDlgItem(w,502))!=(x!=320) ||
    !IsWindowEnabled(GetDlgItem(w,503)))return 0;
 if(round==2||round==4){
   GetCursorPos(&p);
   if(p.x!=arrowTo||p.y!=arrowY)return 0;
   wsprintf(row,"NATIVE BUTTON: cursor logical %d -> %d, same visible position\r\n",
      arrowFrom,arrowTo);print(row);
 }else{
   print((round==1||round==3)?"START OPTIONS reopened native panel\r\n":"START PANNING opened native panel\r\n");
 }
 return 1;
}

static HWND visibleStart(int x,int click)
{
 HWND h,hit;RECT r;POINT p;
 h=GetDlgItem(tstart,1);
 if(!h)return NULL;
 GetWindowRect(h,&r);
 if(r.left<=x||r.left>=x+16||r.right>x+320||
    r.top<160||r.bottom>200)return NULL;
 p.x=r.left+4;p.y=r.top+4;hit=WindowFromPoint(p);
 if(hit!=h){if(hit!=tstart)return NULL; ScreenToClient(tstart,&p);
           if(ChildWindowFromPoint(tstart,p)!=h)return NULL;}
 if(click){
   SetActiveWindow(tstart);SetFocus(h);
   GetWindowRect(h,&r);SetCursorPos(r.left+4,r.top+4);
   if(!PostMessage(h,WM_LBUTTONDOWN,MK_LBUTTON,MAKELONG(4,4)) ||
      !PostMessage(h,WM_LBUTTONUP,0,MAKELONG(4,4)))return NULL;
 }
 return h;
}
