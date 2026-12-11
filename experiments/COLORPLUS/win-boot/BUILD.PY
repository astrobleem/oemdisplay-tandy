"""Cold-start the low CPPAN geometry without changing its permanent backing."""
from pathlib import Path
from importlib.machinery import SourceFileLoader
import argparse

HERE=Path(__file__).resolve().parent
base=SourceFileLoader('cp_boot_base',str(HERE.parent/'win-preflight/BUILDWIN.PY')).load_module()
orig_stage=base.stage
orig_witness=base.make_witness

def stage(ega,fault):
    assert not fault
    orig_stage(ega,False)
    asm=ega/'TSOFT.ASM'
    s=base.read(asm)
    def one(a,b):
        nonlocal s
        s=base.one(s,a,b)
    one('cp_programmed db 0\n','''cp_programmed db 0
public cp_boot_w,cp_boot_h
cp_boot_w dw 640
cp_boot_h dw 400
cp_boot_latched db 0
''')
    a=s.index('cProc TEnable,');b=s.index('cProc TDisable,',a)
    span=s[a:b]
    span=base.one(span,'cBegin\n    mov word ptr diag_markers,1111h','cBegin\n    call cp_boot_select\n    mov word ptr diag_markers,1111h')
    span=base.one(span,'    mov ax,size GDIINFO\n    jmp enable_done','''    les di,device
    mov ax,cp_boot_w
    mov es:[di+8],ax
    mov ax,cp_boot_h
    mov es:[di+10],ax
    cmp cp_boot_w,320
    jne cp_inq_full
    mov word ptr es:[di+4],240
    mov word ptr es:[di+6],180
cp_inq_full:
    mov ax,size GDIINFO
    jmp enable_done''')
    span=base.one(span,'    mov ax,seg shadow_bits','''    les di,device
    mov ax,cp_boot_w
    mov es:[di].bmWidth,ax
    mov shadow_device.bmWidth,ax
    mov ax,cp_boot_h
    mov es:[di].bmHeight,ax
    mov shadow_device.bmHeight,ax
    mov ax,seg shadow_bits''') if span.count('    mov ax,seg shadow_bits')==1 else base.one(span,
      '    mov ax,seg shadow_bits\n    mov word ptr shadow_device.bmBits+2,ax','''    les di,device
    mov ax,cp_boot_w
    mov es:[di].bmWidth,ax
    mov shadow_device.bmWidth,ax
    mov ax,cp_boot_h
    mov es:[di].bmHeight,ax
    mov shadow_device.bmHeight,ax
    mov ax,seg shadow_bits
    mov word ptr shadow_device.bmBits+2,ax''')
    s=s[:a]+span+s[b:]
    one('hp_set proc far\n    push bx\n    push ds\n    mov bx,seg hp_left\n    mov ds,bx\n',
        '''hp_set proc far
    push bx
    push ds
    mov bx,seg hp_left
    mov ds,bx
    cmp cp_boot_w,320
    jne cp_full_origin
    xor ax,ax
    xor dx,dx
cp_full_origin:
''')
    one('    mov word ptr es:[di+8],640\n    mov word ptr es:[di+10],400\n','''    mov ax,cp_boot_w
    mov es:[di+8],ax
    mov ax,cp_boot_h
    mov es:[di+10],ax
''')
    for axis,wide,name in [('Width',640,'w'),('Height',400,'h')]:
        one(f'    cmp shadow_device.bm{axis},{wide}\n',f'    mov ax,cp_boot_{name}\n    cmp shadow_device.bm{axis},ax\n')
    one('xy_row endp\n','xy_row endp\n'+base.read(HERE/'CPROW.INC')+'\n')
    one('sEnd InitSeg\n',base.read(HERE/'CPBOOT.INC')+'\nsEnd InitSeg\n')
    base.write(asm,s)
    defs=ega/'TSOFT.DEF'
    base.write(defs,base.one(base.read(defs),' CpViewportGate @530\n',
            ' CpViewportGate @530\n CpBackingRow @532\n'))
    dib=ega.parent/'SDIB88.ASM'
    t=base.one(base.read(dib),'extrn enabled_flag:BYTE\n',
               'extrn enabled_flag:BYTE\nextrn cp_boot_w:WORD\nextrn cp_boot_h:WORD\n')
    for axis,limit,field in [('right',640,'w'),('bottom',400,'h')]:
        t=base.one(t,f'    cmp bx,{limit}\n    jle sd_clip_{axis}\n    mov bx,{limit}\n',
            f'    cmp bx,cp_boot_{field}\n    jle sd_clip_{axis}\n    mov bx,cp_boot_{field}\n')
    base.write(dib,t)

def witness(w,tools,res,dosbox):
    orig_witness(w,tools,res,dosbox,source=HERE/'CPBOOT.C')

if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    for n in ('repo','tools','dosbox','lease','out'):
        ap.add_argument('--'+n,type=lambda s:Path(s).resolve(),required=True)
    base.stage=stage;base.make_witness=witness
    base.build(**vars(ap.parse_args()))
