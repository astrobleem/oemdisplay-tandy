/* Private real-mode Windows 3.0 guest witness. Include before T2WIT.C. */
#define WINVER 0x0300
#include <windows.h>

static char expected[26],text[80],row[192];
static HFILE logfd;
static HWND self,note,edit;
static int state,round,ticks,ok;
static HDC held;

static void print(LPSTR s)
{
 _lwrite(logfd,s,lstrlen(s));
 _lclose(logfd);
 logfd=_lopen("C:\\APPCHK.LOG",OF_WRITE);
 if(logfd!=HFILE_ERROR)_llseek(logfd,0L,2);
}
static void done(int pass)
{
 ok=pass;
 wsprintf(row,"%s state=%d round=%d ticks=%d\r\n",
          (LPSTR)(pass?"PASS":"FAIL"),state,round,ticks);print(row);
 if(IsWindow(edit))SendMessage(edit,EM_SETMODIFY,0,0L);
 KillTimer(self,1);PostQuitMessage(0);
}
static void advance(int n){state=n;ticks=0;}
static HWND childEdit(HWND parent)
{
 HWND ch;char name[16];
 for(ch=GetWindow(parent,GW_CHILD);ch;ch=GetWindow(ch,GW_HWNDNEXT))
   if(GetClassName(ch,name,sizeof(name))&&!lstrcmpi(name,"Edit"))return ch;
 return NULL;
}
static int readLine(void)
{
 int n;
 *(WORD *)text=sizeof(text)-1;
 n=(int)SendMessage(edit,EM_GETLINE,0,(LONG)(LPSTR)text);
 if(n<0 || n>=(int)sizeof(text))return -1;
 text[n]=0;return n;
}
static int widths(int n)
{
 HDC d=GetDC(0);int pass;
 if(!d)return 0;
 pass=GetSystemMetrics(SM_CXSCREEN)==n&&GetSystemMetrics(SM_CYSCREEN)==200&&
      GetDeviceCaps(d,HORZRES)==n&&GetDeviceCaps(d,VERTRES)==200;
 ReleaseDC(0,d);return pass;
}
static int screenOK(void)
{
 return held&&GetDeviceCaps(held,HORZRES)==640&&GetDeviceCaps(held,VERTRES)==200&&
     GetDeviceCaps(held,NUMCOLORS)==16&&PtVisible(held,600,175)&&
     PtVisible(held,315,160)&&!PtVisible(held,12,20)&&!PtVisible(held,630,192);
}
static int holdScreen(void)
{
 held=GetDC(NULL);
 return held&&IntersectClipRect(held,310,155,630,190)!=ERROR&&screenOK();
}
static HWND leftw,rightw;
static int damageInk(void)
{
 HDC d=GetDC(NULL);int good;
 if(!d)return 0;
 good=PatBlt(d,32,174,8,2,BLACKNESS)&&PatBlt(d,352,174,8,2,BLACKNESS)&&
      GetPixel(d,32,174)==0&&GetPixel(d,352,174)==0;
 ReleaseDC(0,d);
 InvalidateRect(leftw,NULL,FALSE);InvalidateRect(rightw,NULL,FALSE);
 return good;
}
static int inkRestored(void)
{
 HDC d=GetDC(NULL);int good;
 if(!d)return 0;
 good=GetPixel(d,32,174)==0xffff00L&&GetPixel(d,352,174)==0xff00ffL;
 ReleaseDC(0,d);
 return good;
}
#define physical pxphys
#define invert(width,ink) ((ink)^15)
