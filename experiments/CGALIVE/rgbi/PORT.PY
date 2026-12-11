"""Adapt the existing STAGECGA pan renderer; keep fixed and PAN releases untouched."""
from pathlib import Path

def adapt(stage,renderer,owned=False):
    ega=renderer/'EGA'
    read,write,one=stage.read,stage.write,stage.once
    asm=ega/'TSOFT.ASM'
    s=read(asm)
    def insert(a,b):
        nonlocal s
        s=one(s,a,b)
    insert('public shadow_device\n','''public cg_width,cg_height
cg_width dw SCREEN_WIDTH
cg_height dw SCREEN_HEIGHT
cg_picked db 0
public shadow_device
''')
    insert('    mov word ptr diag_markers,1111h\n','''    call cg_choose
    mov word ptr diag_markers,1111h
''')
    insert('    mov ax,size GDIINFO\n    jmp enable_done','''    les di,device
    mov ax,cg_width
    mov es:[di+8],ax
    mov ax,cg_height
    mov es:[di+10],ax
    cmp cg_width,VIEW_COLS
    jne cg_info_ready
    mov word ptr es:[di+4],240
    mov word ptr es:[di+6],180
cg_info_ready:
    mov ax,size GDIINFO
    jmp enable_done''')
    insert('    mov word ptr shadow_device.bmBits+2,ax','''    les di,device
    mov bx,cg_width
    mov es:[di].bmWidth,bx
    mov bx,cg_height
    mov es:[di].bmHeight,bx
    mov bx,word ptr shadow_device.bmWidthPlanes
    mov word ptr es:[di].bmWidthPlanes,bx
    mov word ptr shadow_device.bmBits+2,ax''')
    insert('    mov ds,bx\n    or ax,ax\n    jns pan_set_xlo','''    mov ds,bx
    cmp cg_width,VIEW_COLS
    jne cg_pan_allowed
    xor ax,ax
    xor dx,dx
cg_pan_allowed:
    or ax,ax
    jns pan_set_xlo''')
    insert('    mov word ptr es:[di+8],SCREEN_WIDTH\n    mov word ptr es:[di+10],SCREEN_HEIGHT\n','''    mov ax,cg_width
    mov es:[di+8],ax
    mov ax,cg_height
    mov es:[di+10],ax
''')
    insert('sEnd InitSeg\n',read(Path(__file__).with_name('CGVIEW.INC'))+'\nsEnd InitSeg\n')
    defs=ega/'TSOFT.DEF'
    d=one(read(defs),' CheckCursor @104\n',' CheckCursor @104\n CgViewProbe @530\n')
    if owned:
        insert('sEnd InitSeg\n',read(Path(__file__).with_name('CGTXN.INC'))+'\nsEnd InitSeg\n')
        d=one(d,' CgViewProbe @530\n',' CgViewProbe @530\n CgFixtureShape @531\n')
    dib=renderer/'SDIB88.ASM'
    t=one(read(dib),'extrn enabled_flag:BYTE\n','extrn enabled_flag:BYTE\nextrn cg_width:WORD\nextrn cg_height:WORD\n')
    for edge,limit,name in [('right',320,'width'),('bottom',200,'height')]:
        t=one(t,f'    cmp bx,{limit}\n    jle sd_clip_{edge}\n    mov bx,{limit}\n',
                f'    cmp bx,cg_{name}\n    jle sd_clip_{edge}\n    mov bx,cg_{name}\n')
    write(asm,s);write(defs,d);write(dib,t)
