/* Windows 3.0 taskbar. Measure the same font used by both USER and GDI. */
#define WINVER 0x0300
#include <windows.h>
#include "TSBAR.H"

static int max2(int a,int b){return a>b?a:b;}
static int extent(HDC dc,char *s){return (int)LOWORD(GetTextExtent(dc,s,lstrlen(s)));}

void FAR TSBarMeasure(HWND owner,int width,TSBAR *bar)
{
    HDC dc;
    HFONT old;
    TEXTMETRIC tm;
    int h=8, start=40, clock=40, em=8, i, digit, widest;
    char one[2];
    dc=GetDC(owner);
    if(dc){
        old=(HFONT)SelectObject(dc,GetStockObject(SYSTEM_FONT));
        if(GetTextMetrics(dc,&tm) && tm.tmHeight>0){
            h=tm.tmHeight;
            /* Ink width matters on this driver: W and i are not cells. */
            em=max2(1,extent(dc,"n"));
            start=extent(dc,"Start"); /* USER does not draw the '&'. */
            widest=0;one[1]=0;
            for(i=0;i<10;i++){one[0]=(char)('0'+i);digit=extent(dc,one);
                if(digit>widest)widest=digit;}
            clock=max2(4*widest+extent(dc,":"),extent(dc,"NoClk"));
            if(start<1)start=5*em;
            if(clock<1)clock=5*em;
        }
        if(old)SelectObject(dc,old);
        ReleaseDC(owner,dc);
    }
    bar->inset=max2(1,(h+4)/8);
    bar->buttonHeight=h+2*max2(2,(h+3)/4);
    bar->height=bar->buttonHeight+2*bar->inset;
    bar->buttonWidth=start+2*max2(3,em);
    bar->clockPad=max2(2,(em+1)/2);
    bar->clockWidth=clock+2*bar->clockPad;
    if(bar->buttonWidth>width-bar->clockWidth-2*bar->inset)
        bar->buttonWidth=max2(1,width-bar->clockWidth-2*bar->inset);
    bar->textHeight=h;
}
