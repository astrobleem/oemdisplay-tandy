/* Each boot tests one stock Win3.0 desktop shape using the same DISPLAY.DRV.
 * The private viewport operation never touches USER/GDI's retained objects. */
#define WINVER 0x0300
#include <windows.h>
#include <string.h>

typedef WORD (FAR PASCAL *PROBE)(WORD);
typedef WORD (FAR PASCAL *VIEW)(WORD,WORD);
typedef WORD (FAR PASCAL *SHAPE)(void FAR*);
typedef WORD (FAR PASCAL *MOVE)(WORD,WORD);
typedef struct {WORD x,y,w,h,stride,color;BYTE mask[4];} MASK;
static MASK dot={0,0,2,2,1,0,{255,255,128,64}};
static volatile BYTE FAR *video=(volatile BYTE FAR *)0xb0000000L;
static BYTE saved[16384];
static DWORD pcInk[]={
    0x000000L,0x000080L,0x008000L,0x008080L,
    0x800000L,0x800080L,0x808000L,0x808080L,
    0x404040L,0x0000ffL,0x00ff00L,0x00ffffL,
    0xff0000L,0xff00ffL,0xffff00L,0xffffffL
};
static BYTE pcPacked[]={0,4,2,6,1,5,3,7,8,12,10,14,9,13,11,15};
static HFILE logf;
static PROBE probe;
static VIEW view;
static SHAPE shape;
static MOVE move;
static int good=1;

static void need(char *name,int v){
    char b[80];int n=wsprintf(b,"%s=%d\r\n",(LPSTR)name,!!v);
    _lwrite(logf,b,n);if(!v)good=0;
}
static void values(char *tag,int a,int b){
    char s[80];int n=wsprintf(s,"OBS %s=%d,%d\r\n",(LPSTR)tag,a,b);_lwrite(logf,s,n);
}
static int nibble(int x,int y){
    WORD a=(y&1)*8192+(y/2)*80+x/2;int v=video[a];
    return (x&1)?v&15:v>>4;
}
static void snap(void){unsigned i;for(i=0;i<sizeof(saved);i++)saved[i]=video[i];}
static int match(WORD changed,int mask){
    unsigned i;for(i=0;i<sizeof(saved);i++)
        if(video[i]!=(BYTE)(saved[i]^(i==changed?mask:0)))return 0;
    return 1;
}
static int dims(HDC dc,int w,int h){
    RECT r;
    return GetSystemMetrics(SM_CXSCREEN)==w&&GetSystemMetrics(SM_CYSCREEN)==h&&
        GetDeviceCaps(dc,HORZRES)==w&&GetDeviceCaps(dc,VERTRES)==h&&
        GetDeviceCaps(dc,PLANES)*GetDeviceCaps(dc,BITSPIXEL)==4&&
        GetClipBox(dc,&r)>0&&!r.left&&!r.top&&r.right==w&&r.bottom==h;
}

int PASCAL WinMain(HINSTANCE ins,HINSTANCE prev,LPSTR cmd,int show){
    HMODULE display;
    HDC dc=0,again=0;
    int w,h,x,y,i,j,want,ok=1,pcx,pcy,old=0;
    WORD last=8192+99*80+79;
    if(prev||GetWinFlags()&WF_PMODE)return 1;
    logf=_lcreat("C:\\CPLAY.LOG",0);
    if(logf==HFILE_ERROR)return 2;
    w=GetPrivateProfileInt("Test","Width",0,"C:\\P1WIN.INI");
    h=w==160?200:240;
    need("PROGMAN",GetModuleHandle("PROGMAN")!=0);
    display=GetModuleHandle("DISPLAY");
    if(!display){good=0;goto done;}
    probe=(PROBE)GetProcAddress(display,"LAYOUTPROBE");
    view=(VIEW)GetProcAddress(display,"PC1VIEW");
    shape=(SHAPE)GetProcAddress(display,MAKEINTRESOURCE(102));
    move=(MOVE)GetProcAddress(display,MAKEINTRESOURCE(103));
    need("PRIVATE_PROFILE",probe&&view&&shape&&move&&probe(6)==0x5031&&
        *(volatile BYTE FAR *)0x00400049L==4&&(w==160||w==320));
    if(!good)goto done;
    dc=GetDC(0);
    need("STOCK_GEOMETRY",dc&&dims(dc,w,h));
    if(!good)goto done;
    values("DESKTOP",probe(0),probe(1));
    values("CAPS",GetDeviceCaps(dc,HORZRES),GetDeviceCaps(dc,VERTRES));
    values("BACKING",probe(4),probe(5)/100);
    need("SAME_BACKING",probe(0)==w&&probe(1)==h&&probe(4)==160&&probe(5)==38400);
    need("START_HOME",probe(2)==0&&probe(3)==0);
    shape(0);
    for(j=190;j<192;j++)for(i=0;i<16;i++)SetPixel(dc,i+32,j,pcInk[i]);
    for(j=190;j<192;j++)for(i=0;i<16;i++)if(nibble(i+32,j)!=pcPacked[i])ok=0;
    need("SIXTEEN_INKS_BOTH_BANKS",ok);
    ok=1;
    x=154;y=195;
    need("BASE_PAINT",PatBlt(dc,x,y,27,12,WHITENESS));
    old=SaveDC(dc);
    need("APP_CLIP",old>0&&IntersectClipRect(dc,158,198,174,202)>0&&
        PatBlt(dc,x,y,27,12,BLACKNESS));
    if(old>0){need("RESTORE_CLIP",RestoreDC(dc,old));old=0;}
    for(j=195;j<200;j++)for(i=154;i<160;i++){
        want=i>=158&&j>=198?0:15;
        if(nibble(i,j)!=want)ok=0;
    }
    need("CLIPPED_HOME_BOTH_BANKS",ok);
    snap();
    if(w==320){
        /* These pixels belong to the logical desktop, but not to the
         * current physical viewport. Both paints must leave VRAM alone. */
        SetPixel(dc,174,201,RGB(255,0,0));
        SetPixel(dc,166,205,RGB(0,255,0));
        need("HIDDEN_PAINT_UNTOUCHED",match(0,0));
        need("HIDDEN_LOGICAL",GetPixel(dc,174,201)==RGB(255,0,0)&&
            GetPixel(dc,166,205)==RGB(0,255,0));
        need("PAN_ODD",view(7,13)&&probe(2)==7&&probe(3)==13);
        /* x=166 is last visible logical x; y=212 is last visible row. */
        need("EDGE_GREEN",nibble(159,192)==10);
        snap();
        SetPixel(dc,167,205,RGB(255,0,0));
        need("NEXT_PIXEL_HIDDEN_ONE_NIBBLE",match(0,0)&&
            GetPixel(dc,167,205)==RGB(255,0,0)&&nibble(159,192)==10);
        ok=view(160,40)&&probe(2)==160&&probe(3)==40;
        values("EDGE_PAIR",nibble(14,161),nibble(6,165));
        values("EDGE_ADJACENT",nibble(7,165),nibble(8,165));
        need("PAN_EDGE",ok&&nibble(14,161)==12&&nibble(6,165)==10&&nibble(7,165)==12);
        snap();
        need("OUT_OF_RANGE_REFUSED",!view(161,40)&&!view(160,41)&&!view((WORD)-1,0)&&
            probe(2)==160&&probe(3)==40&&match(0,0));
        pcx=160;pcy=40;
    }else{
        need("FIXED_REFUSES",!view(1,0)&&!view(0,1)&&!view((WORD)-1,0)&&
            probe(2)==0&&probe(3)==0&&match(0,0));
        pcx=0;pcy=0;
    }
    need("HELD_STOCK_GEOMETRY",dims(dc,w,h));
    again=GetDC(0);
    need("FRESH_STOCK_GEOMETRY",again&&dims(again,w,h));
    if(again){ReleaseDC(0,again);again=0;}
    if(!good)goto done;

    /* Direct actual display DDI cursor hooks, not a physical mouse claim.
     * An exact two-pixel mask straddles the lower video edge; test nibble
     * save-under, a clipped onscreen redraw, and moving fully outside. */
    SetPixel(dc,pcx+159,pcy+199,RGB(255,255,255));
    move(pcx+160,pcy+200);
    need("SHAPE_OFFSCREEN",shape((LPVOID)&dot)&&!probe(7));
    snap();
    need("CURSOR_ONLY_TARGET_NIBBLE",move(pcx+159,pcy+199)&&probe(7)&&match(last,15));
    SetPixel(dc,pcx+159,pcy+199,RGB(0,0,0));
    need("CURSOR_OVER_REDRAW",probe(7)&&nibble(159,199)==15);
    move(pcx+160,pcy+200);
    need("CURSOR_DISAPPEARS",!probe(7)&&nibble(159,199)==0);
    saved[last]&=0xf0;
    need("CURSOR_SAVED_UNDER_RESTORED",match(0,0));
    shape(0);
    need("RETURN_HOME",view(0,0)&&probe(2)==0&&probe(3)==0&&dims(dc,w,h));
done:
    if(shape)shape(0);
    if(dc)ReleaseDC(0,dc);
    need("PASS",good);
    _lclose(logf);
    ExitWindows(0,0);
    return 0;
}
