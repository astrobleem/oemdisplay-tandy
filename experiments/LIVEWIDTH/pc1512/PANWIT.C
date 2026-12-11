/* PC1512 disposable app-entry viewport witness.  All 16 Windows inks and
   logical GDI geometry stay live; two visible inks identify the viewport. */
static PXSTATE pan, px;
static SETBITS set;
static MOVEBITS move;
static int origins[]={0,8,320,320,0,640};
static char chars[]="Pan123";
static HWND leftw,rightw;
static WORD driverCounts[3];
static int vx(POINT pt){return pt.x;}
static int verify(int origin)
{
    HDC h;POINT xy;RECT r;int i,w=origin==640?640:320,lo=(origin==640?0:origin);
    int x=lo+32, y=174, phys=32, ink=origin==320?13:11;
    HWND want=origin==320?rightw:leftw;
    if (origin==640) ink=11;
    if (!widths(640)||px(20)!=16||pan(3)!=(WORD)w||pan(2)!=(WORD)(origin==640?0xffff:origin) ||
        px(18)!=(origin==640?640:0)||px(22)!=(origin==640?16:4)||
        pan(1)!=(origin!=640)||px(1)!=driverCounts[0]||px(2)!=driverCounts[1]||px(3)!=driverCounts[2]) {
        print("Wrong logical geometry or physical profile\r\n");return 0;
    }
    if (pan(1041) || pan(1099) || pan(1101) || pan(3)!=(WORD)w) {
        print("Invalid viewport accepted\r\n");return 0;
    }
    if(!IsWindow(note)||!IsWindow(edit)||GetParent(edit)!=note)return 0;
    h=GetDC(0);
    if(!h)return 0;
    if(GetDeviceCaps(h,NUMCOLORS)!=16 || GetBitmapBits(pbitmap,32L,testbytes)!=validbytes){
       ReleaseDC(0,h);return 0;
    }
    for(i=0;i<validbytes;i++)if(pbytes[i]!=testbytes[i]){
       ReleaseDC(0,h);return 0;
    }
    for(i=0;i<16;i++)if(GetPixel(pmem,i,0)!=pxrgb[i]||GetPixel(pmem,i,1)!=pxrgb[15-i]){
       ReleaseDC(0,h);return 0;
    }
    if(GetPixel(h,32,y)!=pxrgb[14] || GetPixel(h,352,y)!=pxrgb[13]){
       print("Immutable logical screen markers failed\r\n");ReleaseDC(0,h);return 0;
    }
    ReleaseDC(0,h);
    SetCursorPos(x,y);GetCursorPos(&xy);GetWindowRect(want,&r);
    if(vx(xy)!=x || xy.y!=y || WindowFromPoint(xy)!=want ||
       x<r.left || x>=r.right || y<r.top || y>=r.bottom) {
       wsprintf(row,"Pointer hit mismatch at %d,%d actual=%d,%d got=%04x want=%04x\r\n",
          x,y,xy.x,xy.y,WindowFromPoint(xy),want);print(row);return 0;
    }
    /* Distinguish native translated overlay pixels from USER's logical
       hit point. Strip never overlaps a window boundary. */
    set(NULL);move(x,y);
    if(physical(w,phys,y)!=ink || !set(&pxshape)){
       wsprintf(row,"Physical native marker=%d expect=%d\r\n",physical(w,phys,y),ink);print(row);return 0;
    }
    for(i=0;i<4;i++)if(physical(w,phys+i,y)!=invert(w,ink)){
       print("Physical cursor did not translate or invert\r\n");return 0;
    }
    set(NULL);
    for(i=0;i<4;i++)if(physical(w,phys+i,y)!=ink){
       print("Cursor erase did not restore underlying pixels\r\n");return 0;
    }
    return 1;
}
LONG FAR PASCAL Witness(HWND h,UINT m,WPARAM w,LPARAM l)
{
    HBRUSH b;PAINTSTRUCT ps;RECT r;int origin;
    if(m==WM_PAINT && (h==leftw||h==rightw)){
       b=CreateSolidBrush(h==leftw?pxrgb[14]:pxrgb[13]);
       BeginPaint(h,&ps);GetClientRect(h,&r);FillRect(ps.hdc,&r,b);
       DeleteObject(b);EndPaint(h,&ps);return 0;
    }
    if(h!=self || m!=WM_TIMER || w!=1)return DefWindowProc(h,m,w,l);
    if(++ticks>65){print("Timed out before evidence\r\n");pan(1100);done(0);return 0;}
    switch(state){
    case 0:
      note=FindWindow("Notepad",NULL);
      if(!note || !(edit=childEdit(note)))break;
      if(!widths(640)||readLine()!=0||!prepareDDB(640)){done(0);break;}
      driverCounts[0]=px(1);driverCounts[1]=px(2);driverCounts[2]=px(3);
      ShowWindow(note,SW_SHOWNORMAL);
      MoveWindow(note,288,17,300,132,TRUE);
      ShowWindow(leftw,SW_SHOWNOACTIVATE);ShowWindow(rightw,SW_SHOWNOACTIVATE);
      InvalidateRect(leftw,NULL,FALSE);InvalidateRect(rightw,NULL,FALSE);
      advance(1);break;
    case 1:
      if(ticks<5)break;
      origin=origins[round];
      if(!pan(origin==640?1100:1000+origin/8)||!verify(origin)){pan(1100);done(0);break;}
      expected[round]=chars[round];expected[round+1]=0;
      SetActiveWindow(note);SetFocus(edit);
      if(!PostMessage(edit,WM_CHAR,chars[round],1L)){pan(1100);done(0);break;}
      advance(2);break;
    case 2:
      if(readLine()!=round+1||lstrcmp(text,expected)||!damageInk())break;
      advance(3);break;
    case 3:
      if(!inkRestored())break;
      origin=origins[round];
      if(!verify(origin)){pan(1100);done(0);break;}
      wsprintf(row,"PASS stage=%u origin=%d phys=%d note=%04x edit=%04x text=%s pointer=%d -> 32\r\n",
         round,origin,pan(3),(WORD)note,(WORD)edit,(LPSTR)expected,(origin==640?32:origin+32));print(row);
      advance(4);break;
    case 4:
      if(ticks<10)break;
      if(++round<6){advance(1);break;}
      done(widths(640)&&pan(3)==640&&pan(2)==0xffff);break;
    }
    return 0;
}
int PASCAL WinMain(HINSTANCE ins,HINSTANCE prev,LPSTR cmd,int show)
{
    WNDCLASS c;MSG msg;HFILE permit;char tag[19];HMODULE d;
    if(prev)return 1;
    permit=_lopen("C:\\APPCHK.TAG",OF_READ);
    if(permit==HFILE_ERROR)return 1;
    if(_lread(permit,tag,18)!=18 || _lclose(permit)==HFILE_ERROR)return 1;
    tag[18]=0;if(lstrcmp(tag,"DISPOSABLE APPTEST"))return 1;
    logfd=_lcreat("C:\\APPCHK.LOG",0);if(logfd==HFILE_ERROR)return 1;
    print("PC1512 Windows horizontal panning witness\r\n");
    d=GetModuleHandle("DISPLAY");
    pan=(PXSTATE)GetProcAddress(d,MAKEINTRESOURCE(513));
    px=(PXSTATE)GetProcAddress(d,MAKEINTRESOURCE(510));
    set=(SETBITS)GetProcAddress(d,MAKEINTRESOURCE(102));
    move=(MOVEBITS)GetProcAddress(d,MAKEINTRESOURCE(103));
    if(!pan||!px||!set||!move||pan(0)!=0x5058||px(19)!=0x5043){
       print("No pan capability\r\n");ExitWindows(0L,0);return 1;
    }
    c.style=0;c.lpfnWndProc=Witness;c.cbClsExtra=0;c.cbWndExtra=0;c.hInstance=ins;
    c.hIcon=0;c.hCursor=0;c.hbrBackground=0;c.lpszMenuName=0;c.lpszClassName="PanWitness";
    if(!RegisterClass(&c))return 1;
    self=CreateWindow("PanWitness","",WS_POPUP,0,0,1,1,0,0,ins,0);
    leftw=CreateWindow("PanWitness","Left crop",WS_POPUP,16,164,68,26,0,0,ins,0);
    rightw=CreateWindow("PanWitness","Right crop",WS_POPUP,336,164,68,26,0,0,ins,0);
    if(!self||!leftw||!rightw)return 1;
    if(WinExec("NOTEPAD.EXE",SW_SHOWNORMAL)>32 && SetTimer(self,1,180,0))
       while(GetMessage(&msg,0,0,0)){TranslateMessage(&msg);DispatchMessage(&msg);}
    DestroyWindow(rightw);DestroyWindow(leftw);DestroyWindow(self);
    if(logfd!=HFILE_ERROR)_lclose(logfd);
    ExitWindows(0L,0);return ok?0:1;
}
