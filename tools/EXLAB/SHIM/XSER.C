/* EXLAB USER shim: counts the drawing calls that USER makes for a program. */
#define STRICT
#include <windows.h>
void FAR PASCAL XCOUNT(HDC,int,int,int,int,int);
/* Wine draws a taskbar of its own along the bottom. It is not part of any program, so it stays
 * out of the pictures unless RUN.PY --taskbar asks for it (to restore a minimized window). */
int FAR PASCAL LibMain(HINSTANCE h,WORD ds,WORD heap,LPSTR cmd){HWND bar;
 if(!GetProfileInt("exlab","taskbar",0)&&(bar=FindWindow("Shell_TrayWnd",NULL))!=NULL)ShowWindow(bar,SW_HIDE);
 if(heap)UnlockData(0);return 1;}
#define F FAR PASCAL _export _loadds
static void rc(HDC d,const RECT FAR *r,int t){XCOUNT(d,r->left,r->top,r->right-r->left,r->bottom-r->top,t);}
int F XFillRect(HDC d,const RECT FAR *r,HBRUSH b){rc(d,r,0);return FillRect(d,r,b);}
int F XFrameRect(HDC d,const RECT FAR *r,HBRUSH b){int w=r->right-r->left,h=r->bottom-r->top;XCOUNT(d,r->left,r->top,w,1,0);XCOUNT(d,r->left,r->bottom-1,w,1,0);XCOUNT(d,r->left,r->top,1,h,0);XCOUNT(d,r->right-1,r->top,1,h,0);return FrameRect(d,r,b);}
void F XInvertRect(HDC d,const RECT FAR *r){rc(d,r,0);InvertRect(d,r);}
int F XDrawText(HDC d,LPCSTR s,int n,RECT FAR *r,UINT f){DWORD e;if(n<0)n=lstrlen(s);if(!(f&DT_CALCRECT)){e=GetTextExtent(d,s,n);XCOUNT(d,r->left,r->top,LOWORD(e),HIWORD(e),n);}return DrawText(d,s,n,r,f);}
BOOL F XDrawIcon(HDC d,int x,int y,HICON i){XCOUNT(d,x,y,32,32,0);XCOUNT(d,x,y,32,32,0);return DrawIcon(d,x,y,i);}
HDC F XBeginPaint(HWND w,PAINTSTRUCT FAR *p){HDC d=BeginPaint(w,p);if(GetClassWord(w,GCW_HBRBACKGROUND))XCOUNT(d,p->rcPaint.left,p->rcPaint.top,p->rcPaint.right-p->rcPaint.left,p->rcPaint.bottom-p->rcPaint.top,0);return d;}
void F XScrollWindow(HWND w,int x,int y,const RECT FAR *r,const RECT FAR *c){RECT q;HDC d;GetClientRect(w,&q);if(r)q=*r;d=GetDC(w);XCOUNT(d,q.left,q.top,q.right-q.left,q.bottom-q.top,0);ReleaseDC(w,d);ScrollWindow(w,x,y,r,c);}

HBITMAP FAR PASCAL XCREATEDIBITMAP(HDC,BITMAPINFOHEADER FAR *,DWORD,const void FAR *,BITMAPINFO FAR *,UINT);
HBITMAP F XLoadBitmap(HINSTANCE h,LPCSTR n){HRSRC r;HGLOBAL g;BITMAPINFO FAR *b;HBITMAP o=0;HDC d;int c;if(!h||!(r=FindResource(h,n,RT_BITMAP)))return LoadBitmap(h,n);
 g=LoadResource(h,r);b=(BITMAPINFO FAR *)LockResource(g);if(b){c=(int)b->bmiHeader.biClrUsed;if(!c&&b->bmiHeader.biBitCount<=8)c=1<<b->bmiHeader.biBitCount;d=GetDC(NULL);
 o=XCREATEDIBITMAP(d,&b->bmiHeader,CBM_INIT,(char FAR *)b+b->bmiHeader.biSize+c*4,b,DIB_RGB_COLORS);ReleaseDC(NULL,d);UnlockResource(g);}FreeResource(g);return o;}
