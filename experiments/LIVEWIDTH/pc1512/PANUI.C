/* PC1512-only viewport owner. Other display panners remain dispatcher-owned. */
typedef WORD (FAR PASCAL *P15VIEW)(WORD);
#define P15LEFT 501
#define P15RIGHT 502
#define P15OFF 503
static HWND p15view;
static const char p15class[]="P15PanPanel";

static P15VIEW panProbe(void)
{
 HMODULE d=GetModuleHandle("DISPLAY");P15VIEW p,q;
 if(!d)return NULL;
 p=(P15VIEW)GetProcAddress(d,"P15PanControl");
 q=(P15VIEW)GetProcAddress(d,"P15XControl");
 if(!p||!q||q(19)!=0x5043||q(20)!=16||p(0)!=0x5058)return NULL;
 return p;
}

int FAR PASCAL ShellP15PanState(void)
{
 P15VIEW p=panProbe();
 return p?(int)p(1):-1;
}

int FAR PASCAL ShellP15PanOrigin(void)
{
 P15VIEW p=panProbe();WORD x;
 if(!p||!p(1))return 0;
 x=p(2);return x<=320?(int)x:0;
}

static void p15StartChanged(void)
{
 HWND start=FindWindow("TandyStart",NULL);
 if(start)PostMessage(start,WM_USER+185,0,0L);
}

static void panPanelMove(HWND w,WORD old,WORD next)
{
 POINT pt;char label[44];
 wsprintf(label,"Pan: %u-%u / 640",next,next+319);
 SetWindowText(w,label);
 SetWindowPos(w,NULL,next+8,105,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
 EnableWindow(GetDlgItem(w,P15LEFT),next!=0);
 EnableWindow(GetDlgItem(w,P15RIGHT),next!=320);
 GetCursorPos(&pt);
 /* Keep a pointer already visible in the same local spot when moving
    the panel. USER's logical coordinates still follow the desktop. */
 if(old!=next && pt.x>=(int)old && pt.x<(int)old+320)
     SetCursorPos(pt.x+(int)next-(int)old,pt.y);
 p15StartChanged();
}

LONG FAR PASCAL P15PanelProc(HWND w,UINT msg,WPARAM wp,LPARAM lp)
{
 P15VIEW p;WORD old,next;
 if(msg==WM_DESTROY){if(p15view==w)p15view=NULL;return 0;}
 if(msg==WM_KEYDOWN && wp==VK_ESCAPE){msg=WM_CLOSE;wp=0;}
 if(msg==WM_CLOSE || (msg==WM_COMMAND && wp==P15OFF)){
   p=panProbe();
   if(p && p(1) && (!p(1100)||p(1))) { MessageBeep(0);return 0; }
   p15StartChanged();DestroyWindow(w);return 0;
 }
 if(msg==WM_COMMAND && (wp==P15LEFT||wp==P15RIGHT)){
   p=panProbe();
   if(!p||!p(1)){MessageBeep(0);return 0;}
   old=p(2);next=wp==P15LEFT?0:320;
   if(old<=320 && old!=next && p(1000+next/8) && p(2)==next)
     panPanelMove(w,old,next);
   return 0;
 }
 return DefWindowProc(w,msg,wp,lp);
}

static BOOL panShow(HINSTANCE ins,P15VIEW p)
{
 WNDCLASS c;WORD x=p(2);HWND ch1,ch2,ch3;
 if(x>320)return FALSE;
 if(IsWindow(p15view)){SetActiveWindow(p15view);return TRUE;}
 if(!GetClassInfo(ins,p15class,&c)){
   c.style=0;c.lpfnWndProc=P15PanelProc;c.cbClsExtra=0;c.cbWndExtra=0;
   c.hInstance=ins;c.hIcon=NULL;c.hCursor=LoadCursor(NULL,IDC_ARROW);
   c.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);c.lpszMenuName=NULL;c.lpszClassName=p15class;
   if(!RegisterClass(&c))return FALSE;
 }
 p15view=CreateWindow(p15class,"Pan",
         WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN,
         x+8,105,158,50,NULL,NULL,ins,NULL);
 if(!p15view)return FALSE;
 ch1=CreateWindow("BUTTON","Left",WS_CHILD|WS_VISIBLE|WS_TABSTOP,
                  5,5,43,16,p15view,(HMENU)P15LEFT,ins,NULL);
 ch2=CreateWindow("BUTTON","Right",WS_CHILD|WS_VISIBLE|WS_TABSTOP,
                  52,5,43,16,p15view,(HMENU)P15RIGHT,ins,NULL);
 ch3=CreateWindow("BUTTON","Off",WS_CHILD|WS_VISIBLE|WS_TABSTOP,
                  99,5,43,16,p15view,(HMENU)P15OFF,ins,NULL);
 if(!ch1||!ch2||!ch3){DestroyWindow(p15view);return FALSE;}
 ShowWindow(p15view,SW_SHOWNORMAL);
 panPanelMove(p15view,x,x);
 return TRUE;
}

BOOL FAR PASCAL ShellP15PanCommand(HWND owner,HINSTANCE ins,BOOL settings)
{
 P15VIEW p=panProbe();BOOL entered=FALSE;
 if(!p)return FALSE;
 if(p(1)){
   if(!settings){
     if(!p(1100) || p(1))return FALSE;
     if(IsWindow(p15view))DestroyWindow(p15view);
     p15StartChanged();
     return TRUE;
   }
 }else{
   if(settings||!p(1000)||!p(1))return FALSE;
   entered=TRUE;
 }
 if(panShow(ins,p))return TRUE;
 if(entered){p(1100);p15StartChanged();}
 return FALSE;
}

/* Let the actual Start cascades own the pointer and visible z-order. */
void FAR PASCAL ShellP15MenuPane(BOOL tracking)
{
 static HWND hidden;
 if(tracking){
   if(IsWindow(p15view) && IsWindowVisible(p15view)){
     hidden=p15view;ShowWindow(hidden,SW_HIDE);
   }
 }else if(hidden){
   if(hidden==p15view && IsWindow(hidden))ShowWindow(hidden,SW_SHOWNOACTIVATE);
   hidden=NULL;
 }
}
