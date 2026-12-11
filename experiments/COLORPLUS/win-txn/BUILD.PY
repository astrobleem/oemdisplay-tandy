"""Build only the contained same-backing ColorPlus live geometry trial."""
from pathlib import Path
from importlib.machinery import SourceFileLoader
import argparse

HERE=Path(__file__).resolve().parent
boot=SourceFileLoader('txn_boot',str(HERE.parent/'win-boot/BUILD.PY')).load_module()
base=boot.base
common_stage=boot.stage
common_witness=boot.orig_witness

def stage(ega,fault):
    common_stage(ega,fault)
    p=ega/'TSOFT.ASM'
    base.write(p,base.one(base.read(p),'sEnd InitSeg\n',base.read(HERE/'CPTXN.INC')+'\nsEnd InitSeg\n'))
    p=ega/'TSOFT.DEF'
    base.write(p,base.one(base.read(p),' CpBackingRow @532\n',' CpBackingRow @532\n CpCommitShape @533\n'))

def witness(w,tools,res,dosbox,controller=HERE/'CPTXN.C',stock=None):
    # Reuse only the exact verified read-only stock GDI/USER classifiers.
    src=base.read(HERE.parent/'win-layout/CPLAY.C')
    src=src[:src.index('long FAR PASCAL TestWnd')]
    def one(a,b):
        nonlocal src
        src=base.one(src,a,b)
    one('static int gdiCache(HDC h,int w,int ht){','''typedef struct {HGLOBAL gd,us;WORD FAR *caps;WORD FAR *ud;HRGN screen;WORD fx,fy;} LOCKMAP;

static int gdiCache(HDC h,int w,int ht,LOCKMAP *keep){''')
    one('ok=p[0]==0x0300&&p[4]==w&&p[5]==ht&&GetDeviceCaps(h,HORZRES)==w&&GetDeviceCaps(h,VERTRES)==ht;', '''ok=p[0]==0x0300&&p[4]==w&&p[5]==ht&&GetDeviceCaps(h,HORZRES)==w&&GetDeviceCaps(h,VERTRES)==ht;
                if(ok&&keep){keep->gd=block;keep->caps=(WORD FAR*)p;block=0;}''')
    pos=src.index('static int userCache')
    src=base.one(src[:pos],'    GlobalUnlock(block);\ndone:',
                 '    if(block)GlobalUnlock(block);\ndone:')+src[pos:]
    one('static int userCache(int w,int h){','static int userCache(int w,int h,LOCKMAP *keep){')
    one('if(GetRgnBox((HRGN)p[0x061a/2],&box)==SIMPLEREGION&&dims(&box,w,h))ok=1;', '''if(GetRgnBox((HRGN)p[0x061a/2],&box)==SIMPLEREGION&&dims(&box,w,h)){
        ok=1;
        if(keep){keep->us=block;keep->ud=(WORD FAR*)p;keep->screen=(HRGN)p[0x061a/2];keep->fx=fx;keep->fy=fy;block=0;}
    }''')
    one('freeblock:\n    GlobalUnlock(block);','freeblock:\n    if(block)GlobalUnlock(block);')
    merged=w.with_name('CPMERGE.C')
    base.write(merged,src+'\n'+(base.read(stock)+'\n' if stock else '')+base.read(controller))
    common_witness(w,tools,res,dosbox,source=merged,exports=('TestWnd @1',))

if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    for n in ('repo','tools','dosbox','lease','out'):
        ap.add_argument('--'+n,type=lambda s:Path(s).resolve(),required=True)
    base.stage=stage;base.make_witness=witness
    base.build(**vars(ap.parse_args()))
