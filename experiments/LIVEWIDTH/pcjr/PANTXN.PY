"""Build-only coherent PCjr private transaction and exact stock layout merge."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
def one(s,a,b):
    if s.count(a)!=1: raise ValueError((a,s.count(a)))
    return s.replace(a,b)
def write(p,s):
    p.write_bytes(s.replace("\n","\r\n").encode("latin1"))
def stage(ega):
    a=ega/"TSOFT.ASM";d=ega/"TSOFT.DEF"
    s=a.read_text(encoding="latin1")
    # Keep actual cold inquiry/PDevice observations immutable. Validate
    # that they agree with one another and represent one qualified cold
    # shape, independently of the current trial-local driver rectangle.
    s=one(s,"""    cmp jr_boot_inq_w,bx
    jne jrboot_no
    cmp jr_boot_pdev_w,bx
    jne jrboot_no
""","")
    s=one(s,"""    cmp jr_boot_inq_h,bx
    jne jrboot_no
    cmp jr_boot_pdev_h,bx
    jne jrboot_no
""","")
    s=one(s,"jrboot_aperture_ok:\n",'''jrboot_aperture_ok:
    mov ax,jr_boot_inq_w
    cmp ax,jr_boot_pdev_w
    je jrt_boot_w
    jmp jrboot_no
jrt_boot_w:
    mov bx,jr_boot_inq_h
    cmp bx,jr_boot_pdev_h
    je jrt_boot_h
    jmp jrboot_no
jrt_boot_h:
    cmp ax,320
    jne jrt_boot_large
    cmp bx,200
    je jrt_boot_valid
    jmp jrboot_no
jrt_boot_large:
    cmp ax,640
    je jrt_boot_large_w
    jmp jrboot_no
jrt_boot_large_w:
    cmp bx,400
    je jrt_boot_valid
    jmp jrboot_no
jrt_boot_valid:
''')
    s=one(s,"sEnd InitSeg\n",(HERE/"JRTXN.INC").read_text()+"\nsEnd InitSeg\n")
    write(a,s)
    defs=d.read_text(encoding="latin1")
    assert "@518" not in defs
    write(d,one(defs," JrBootInk @517\n"," JrBootInk @517\n JrCommitShape @518\n"))

def witness(p):
    s=(HERE/"JRLAY.C").read_text()
    s=s[:s.index("long FAR PASCAL TestWnd")]
    s=one(s,"static int gdiCache(HDC h,int w,int ht){",'''typedef struct {HGLOBAL gd,us;WORD FAR *caps;WORD FAR *ud;HRGN screen;WORD fx,fy;} LOCKMAP;

static int gdiCache(HDC h,int w,int ht,LOCKMAP *keep){''')
    s=one(s,"ok=p[0]==0x0300&&p[4]==w&&p[5]==ht&&GetDeviceCaps(h,HORZRES)==w&&GetDeviceCaps(h,VERTRES)==ht;",
        '''ok=p[0]==0x0300&&p[4]==w&&p[5]==ht&&GetDeviceCaps(h,HORZRES)==w&&GetDeviceCaps(h,VERTRES)==ht;
                if(ok&&keep){keep->gd=block;keep->caps=(WORD FAR*)p;block=0;}''')
    pos=s.index("static int userCache")
    s=one(s[:pos],"    GlobalUnlock(block);\ndone:","    if(block)GlobalUnlock(block);\ndone:")+s[pos:]
    s=one(s,"static int userCache(int w,int h){","static int userCache(int w,int h,LOCKMAP *keep){")
    s=one(s,"if(GetRgnBox((HRGN)p[0x061a/2],&box)==SIMPLEREGION&&dims(&box,w,h))ok=1;",
        '''if(GetRgnBox((HRGN)p[0x061a/2],&box)==SIMPLEREGION&&dims(&box,w,h)){
        ok=1;
        if(keep){keep->us=block;keep->ud=(WORD FAR*)p;keep->screen=(HRGN)p[0x061a/2];keep->fx=fx;keep->fy=fy;block=0;}
    }''')
    s=one(s,"freeblock:\n    GlobalUnlock(block);","freeblock:\n    if(block)GlobalUnlock(block);")
    write(p,s+"\n"+(HERE/"JRDC.INC").read_text()+"\n"+(HERE/"JRTXN.C").read_text())
