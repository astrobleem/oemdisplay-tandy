"""Build the private Video II Win3 menu integration test from common test code.
No direct pan request is used to achieve a passing transition.
"""
from pathlib import Path
import subprocess,sys,tempfile
D=Path(__file__).resolve().parent
P=D.parent/'pc1512'

def source():
    s=(D/'PANPRE.C').read_text()+'\n'
    t=(D/'T2WIT.C').read_text()
    s+=t[:t.index('static int adapterWitness(')]
    m=(P/'DWIT.C').read_text()
    s+=m[m.index('static HDC pmem;'):m.index('static int invert(')]
    s+=m[m.index('static int prepareDDB('):m.index('static int adapterWitness(')]
    s+=(P/'PANWIT.C').read_text()
    with tempfile.TemporaryDirectory() as d:
        a=Path(d)/'IN.C';b=Path(d)/'OUT.C';a.write_text(s)
        subprocess.run([sys.executable,P/'PANMENUTEST.PY',a,b],check=True)
        s=b.read_text('latin1')
    def once(a,b):
        nonlocal s
        if s.count(a)!=1:raise ValueError(a)
        s=s.replace(a,b)
    once('static HWND leftw,rightw;\nstatic WORD driverCounts','static WORD driverCounts')
    once('px(20)!=16','px(20)!=7 || px(21)!=0x0100')
    once('px(22)!=(origin==640?16:4)','*(volatile BYTE FAR *)0x00400049L!=(origin==640?10:9)')
    once('pan(0)!=0x5058||px(19)!=0x5043','pan(0)!=0x5650||px(19)!=0x5632')
    once('!prepareDDB(640)','!prepareDDB(640)||!holdScreen()')
    once('if(!IsWindow(note)||','if(!screenOK()||!IsWindow(note)||')
    once('if(++ticks>65){','if(++ticks>80){')
    once('DestroyWindow(rightw);','''if(held)ReleaseDC(NULL,held);
    if(pold)SelectObject(pmem,pold);
    if(pbitmap)DeleteObject(pbitmap);
    if(pmem)DeleteDC(pmem);
    DestroyWindow(rightw);''')
    once('if(WinExec("NOTEPAD.EXE",SW_SHOWNORMAL)>32 && SetTimer(self,1,180,0))','if(WinExec("NOTEPAD.EXE",SW_SHOWNORMAL)>32 && SetTimer(self,1,120,0))')
    once('    return 1;\n}\nstatic unsigned menus', '''    /* Verify every real 16-color nibble in a freshly painted span,
       including the final pixel in the physical row. */
    h=GetDC(0);if(!h)return 0;
    x=lo+w-16;y=156;
    if(!BitBlt(h,x,y,16,1,pmem,0,0,SRCCOPY)){ReleaseDC(0,h);return 0;}
    for(i=0;i<16;i++)if(GetPixel(h,x+i,y)!=pxrgb[i]||pxphys(w,w-16+i,y)!=pxink[i]){
        print("Right-edge span or palette failed\\\\r\\\\n");ReleaseDC(0,h);return 0;
    }
    move(x+15,y);if(!set(&pxshape)){ReleaseDC(0,h);return 0;}
    for(i=0;i<16;i++)if(pxphys(w,w-16+i,y)!=(pxink[i]^(i==15?15:0))){
        print("Right-edge cursor failed\\\\r\\\\n");set(NULL);ReleaseDC(0,h);return 0;
    }
    set(NULL);ReleaseDC(0,h);
    return pxphys(w,w-1,y)==15;
}
static unsigned menus''')
    s=s.replace('PC1512','SL/2').replace('P15PanPanel','T2VPanPanel')
    return s

if __name__=='__main__':
    Path(sys.argv[1]).write_bytes(source().replace('\n','\r\n').encode('latin1'))
