"""Build an isolated original Win3.0 stock-geometry B800 ordinary test."""
from pathlib import Path
import argparse
from importlib.machinery import SourceFileLoader
R=Path(__file__).resolve().parent
S=R
W=SourceFileLoader("yam_ordinary",str(S/"WINRUN.PY")).load_module()
p=argparse.ArgumentParser()
for n in ("tools","dosbox","lease","out"):p.add_argument("--"+n,type=lambda x:Path(x).resolve(),required=True)
a=p.parse_args();a.out.mkdir()
s=(S/"YLTEMP.C").read_text().split("static int trial(int force)",1)[0]
def one(x,y):
 global s
 if s.count(x)!=1:raise ValueError((x,s.count(x)))
 s=s.replace(x,y)
one('GetDeviceCaps(screenDC,HORZSIZE)==(w==160?240:480)','GetDeviceCaps(screenDC,HORZSIZE)==240')
one('GetDeviceCaps(screenDC,VERTSIZE)==(h==200?180:360)','GetDeviceCaps(screenDC,VERTSIZE)==180')
one('out[2]==160&&out[3]==200','out[2]==w&&out[3]==200')
one('((w==160&&h==200&&newW==320&&newH==400)||(w==320&&h==400&&newW==160&&newH==200))',
    '((w==160&&h==200&&newW==320&&newH==200)||(w==320&&h==200&&newW==160&&newH==200))')
one('g[2]=(w==160?240:480);g[3]=(h==200?180:360);','g[2]=240;g[3]=180;')
s=s+'''
static unsigned native4(unsigned x,unsigned y){
    WORD off=((y&1)<<13)+(y>>1)*80+(x>>2);
    BYTE b=*(const volatile BYTE FAR*)(0xb8000000UL+(DWORD)off);
    return (b>>(6-2*(x&3)))&3;
}
static void swatches(void){
    RECT r;
    HBRUSH b;
    COLORREF c[4]={RGB(255,0,0),RGB(0,255,255),RGB(255,0,255),RGB(255,255,255)};
    int i;
    for(i=0;i<4;i++){
        b=CreateSolidBrush(c[i]);
        if(!b)continue;
        SetRect(&r,12+i*32,135,35+i*32,155);
        FillRect(screenDC,&r,b);
        DeleteObject(b);
    }
}
static void hold(char *name,int w){
    char b[80];MSG m;
    HFILE f=_lopen("C:\\STAGE.LOG",OF_WRITE);
    DWORD until;
    if(f==HFILE_ERROR)f=_lcreat("C:\\STAGE.LOG",0);
    if(f!=HFILE_ERROR){
        int n=wsprintf(b,"%s WIDTH=%d HEIGHT=200 COLORS=%d\\r\\n",(LPSTR)name,w,w==160?16:4);
        _llseek(f,0L,2);_lwrite(f,b,n);_lclose(f);
    }
    until=GetTickCount()+1300UL;
    while((long)(until-GetTickCount())>0){
        if(PeekMessage(&m,0,WM_PAINT,WM_PAINT,PM_REMOVE))DispatchMessage(&m);
        else Yield();
    }
}
int PASCAL WinMain(HINSTANCE h,HINSTANCE prev,LPSTR cmd,int show){
    HMODULE drv,user,gdi;
    FARPROC n,o;
    WNDCLASS c;
    LOCKMAP map;
    TEXTMETRIC tm;
    int w,target,i,dd;
    WORD id;
    const COLORREF red=RGB(255,0,0),cyan=RGB(0,255,255);
    if(prev||GetWinFlags()&WF_PMODE)return 1;
    logf=_lcreat("C:\\YAMTEST.LOG",0);
    if(logf==HFILE_ERROR)return 2;
    drv=GetModuleHandle("DISPLAY");user=GetModuleHandle("USER");gdi=GetModuleHandle("GDI");
    ready=(Ready)GetProcAddress(drv,MAKEINTRESOURCE(516));
    changeShape=(Shape)GetProcAddress(drv,MAKEINTRESOURCE(517));
    n=GetProcAddress(gdi,"SELECTVISRGN");o=GetProcAddress(gdi,MAKEINTRESOURCE(105));
    selectVis=n&&n==o?(Visible)n:0;
    n=GetProcAddress(user,"GETINTERNALWINDOWPOS");o=GetProcAddress(user,MAKEINTRESOURCE(460));
    place=n&&n==o?(ReadPlacement)n:0;
    need("OWNED_SHELL",!GetModuleHandle("PROGMAN")&&!GetModuleHandle("TSHELL"));
    need("MATCHED_DRIVER",ready&&changeShape&&selectVis&&place&&ready()==0xb800U&&
      _fstrcmp("YAMAHA B800", "YAMAHA B800")==0);
    if(!good)goto done;
    screenDC=GetDC(0);
    if(!screenDC){good=0;goto done;}
    need("NATIVE_CONTEXT",*(const WORD FAR*)0x00400013UL==640&&*(const BYTE FAR*)0x00400049UL==4&&
         *(const WORD FAR*)0x00400063UL==0x03d4);
    need("EXACT_FONT",GetTextMetrics(screenDC,&tm)&&tm.tmHeight==8&&tm.tmAscent==7);
    w=160;screenFont=8;fullDx=0;fullDy=16;
    need("BOOT_FIXED_160",validate(w,200,0,0));
    if(!good)goto leave;
    memset(&c,0,sizeof(c));c.lpfnWndProc=TestWnd;c.hInstance=h;c.lpszClassName="YOWTest";
    if(!RegisterClass(&c)){good=0;goto leave;}
    inside=CreateWindow("YOWTest","Yamaha mode test",WS_OVERLAPPEDWINDOW,10,40,140,64,0,0,h,0);
    if(!inside){good=0;goto leave;}
    edit=CreateWindow("Edit","same Yam edit!!",WS_CHILD|WS_VISIBLE|WS_BORDER,5,8,110,16,inside,(HMENU)1,h,0);
    ShowWindow(inside,SW_SHOW);UpdateWindow(inside);id=(WORD)edit;
    need("EDIT_OPEN",sameEdit());
    dd=ShowCursor(FALSE);while(dd>=0)dd=ShowCursor(FALSE);while(dd<-1)dd=ShowCursor(TRUE);
    swatches();
    need("HOME_RED",SetPixel(screenDC,159,199,red)==red&&pixel(159,199)==12);
    hold("BOOT_160",w);
    need("BASE_RAW",dump("C:\\YBASE.BIN"));
    for(i=0;i<4&&good;i++){
        target=w==160?320:160;
        if(!admission(&map,w,200,target,200)){need("ADMISSION",0);break;}
        if(admission(&map,w,200,target,200)!=1){need("ADMISS",0);break;}
        if(!change(&map,target,200,0,0)||!validate(target,200,0,0)){
            change(&map,w,200,0,0);unlock(&map);need("ACTUAL_MODE",0);break;
        }
        unlock(&map);
        need("SAME_EDITOR",sameEdit()&&(WORD)edit==id&&GetDeviceCaps(screenDC,NUMCOLORS)==16);
        if(target==320){
            need("PHYSICAL_320X4",SetPixel(screenDC,319,199,cyan)==cyan&&GetPixel(screenDC,319,199)==cyan&&
                  native4(319,199)==1&&!PtVisible(screenDC,320,199));
            if(i==0)need("WIDE_CURSOR",cursorTest(0,0,0));
            hold("LIVE_320",target);
        }else{
            need("PHYSICAL_160X16",GetPixel(screenDC,159,199)==red&&pixel(159,199)==12&&
                  !PtVisible(screenDC,160,199));
            if(i==1)need("NARROW_CURSOR",cursorTest(0,0,1));
            need("RESTORED_RAW",dump(i==1?"C:\\YRET1.BIN":"C:\\YRET2.BIN"));
            hold("LIVE_160",target);
        }
        w=target;
    }
leave:
    if(inside)DestroyWindow(inside);
    ReleaseDC(0,screenDC);
done:
    line("PASS",good);_lclose(logf);ExitWindows(0,0);return 0;
}
'''
s=s.replace('&&\n      _fstrcmp("YAMAHA B800", "YAMAHA B800")==0','')
s=s.replace('        if(!admission(&map,w,200,target,200)){need("ADMISSION",0);break;}\n','')
for name,calls in (("STAGE.LOG",2),("YAMTEST.LOG",1),("YBASE.BIN",1),("YRET1.BIN",1),("YRET2.BIN",1)):
    dospath="C:"+chr(92)+name
    assert s.count(dospath)==calls,(name,s.count(dospath))
    s=s.replace(dospath,"C:"+2*chr(92)+name)
src=a.out/"YAMTEST.C"
W.dos(src,(S/"YLSTOCK.H").read_text()+(S/"YLDC.H").read_text()+s)
print(W.build(a,a.out/"build",src)[0])
