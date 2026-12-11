"""Stage derivative cold-only PC1 B000 profiles; keep old live-width branch intact."""
from pathlib import Path
from importlib.machinery import SourceFileLoader
import re

HERE=Path(__file__).resolve().parent
base=SourceFileLoader('pc1ported',str(HERE.parent/'PORT.PY')).load_module()
one=base.once
read=base.read
write=base.write

def driver(s):
    s=one(s,'SCREEN_HEIGHT equ 200','SCREEN_HEIGHT equ 240')
    s=one(s,'shadow_bits db 32000 dup (0)','shadow_bits db 38400 dup (0)')
    s=one(s,'live_active dw 160','''live_active dw 160
public pc1_x,pc1_y
pc1_x dw 0
pc1_y dw 0
pc1_height dw 200''')
    s=one(s,'; Both formats use 80 bytes/line','; Both formats use 80 bytes/line')
    macros=read(HERE/'P1PAN.INC')
    macros=macros[macros.index('P1Load macro'):macros.index('p1armed db')]
    s=base.replace_block(s,'public FlushShadow,FlushRows','; Translate a screen argument',
        macros+read(HERE/'WINBLIT.INC')+'\n')
    s=one(s,'boot_width_section db "PC1 Width",0','boot_width_section db "PC1 viewport",0')
    s=one(s,'boot_width_key db "StartWidth",0','boot_width_key db "DesktopWidth",0')
    s=one(s,'    mov live_width,320\nboot_width_ready:', '''    mov live_width,320
    mov pc1_height,240
boot_width_ready:''')
    s=one(s,'    mov es:[di+8],ax','''    mov es:[di].dpHorzRes,ax
    mov ax,pc1_height
    mov es:[di].dpVertRes,ax
    mov ax,live_width
    mov es:[di].dpMLoVpt,ax
    mov es:[di].dpMHiVpt,ax
    mov ax,pc1_height
    neg ax
    mov es:[di].dpMLoVpt+2,ax
    mov es:[di].dpMHiVpt+2,ax''')
    s=one(s,'    mov live_active,ax\n    mov ax,seg shadow_bits','''    mov live_active,ax
    mov ax,pc1_height
    mov es:[di].bmHeight,ax
    mov shadow_device.bmHeight,ax
    mov bx,40
    mul bx
    mov word ptr es:[di].bmWidthPlanes,ax
    mov word ptr shadow_device.bmWidthPlanes,ax
    mov ax,seg shadow_bits''')
    s=one(s,'    mov cx,16000','    mov cx,19200')
    s=one(s,'''    mov al,00ah
    cmp live_active,320
    je PC1Mode
    or al,040h
PC1Mode:''','    mov al,04ah')
    s=one(s,'''    mov al,030h
    cmp live_active,320
    je PC1Color
    xor al,al
PC1Color:''','    xor al,al')
    s=one(s,'    inc live_disables','    mov pc1_x,0\n    mov pc1_y,0\n    inc live_disables')
    s=base.replace_block(s,'cProc LayoutProbe,','cProc TControl,','''; Private read-only evidence, no legacy runtime size commands.
cProc LayoutProbe,<FAR,PUBLIC,WIN,PASCAL>,<bx>
    parmW action
cBegin
    xor ax,ax
    cmp enabled_flag,1
    jne PC1ObserveOut
    mov bx,action
    cmp bx,0
    jne PC1ObserveHeight
    mov ax,live_active
    jmp short PC1ObserveOut
PC1ObserveHeight:
    cmp bx,1
    jne PC1ObserveX
    mov ax,pc1_height
    jmp short PC1ObserveOut
PC1ObserveX:
    cmp bx,2
    jne PC1ObserveY
    mov ax,pc1_x
    jmp short PC1ObserveOut
PC1ObserveY:
    cmp bx,3
    jne PC1ObserveStride
    mov ax,pc1_y
    jmp short PC1ObserveOut
PC1ObserveStride:
    cmp bx,4
    jne PC1ObserveLength
    mov ax,160
    jmp short PC1ObserveOut
PC1ObserveLength:
    cmp bx,5
    jne PC1ObserveFamily
    mov ax,38400
    jmp short PC1ObserveOut
PC1ObserveFamily:
    cmp bx,6
    jne PC1ObserveDrawn
    mov ax,5031h
    jmp short PC1ObserveOut
PC1ObserveDrawn:
    cmp bx,7
    jne PC1ObserveOut
    mov al,tc_drawn
PC1ObserveOut:
cEnd
''')
    return s

def pointer(s):
    s=one(s,'    externW live_active','    externW pc1_x\n    externW pc1_y')
    s=one(s,'    mov ax,live_active\n    cmp tc_right,ax','    mov ax,160\n    cmp tc_right,ax')
    s=one(s,'''    mov cl,1
    cmp live_active,160
    je pc1_left
    inc cl
pc1_left:''','    mov cl,1')
    s=one(s,'''    cmp live_active,160
    je pc1_nibble
    call pc1_pair
    jmp pc1_next
pc1_nibble:
''','')
    s=re.sub(r'(?ms)^; SI is mask offset, BL bit within mask, AX absolute pixel X\.\n.*?^pc1_pair endp\n','',s,count=1)
    s=one(s,'    sub ax,tc_hot_x','    sub ax,tc_hot_x\n    sub ax,pc1_x')
    s=one(s,'    sub ax,tc_hot_y','    sub ax,tc_hot_y\n    sub ax,pc1_y')
    if 'live_active' in s:raise ValueError('cursor still uses logical width as hardware depth')
    return s

def stage(renderer,transaction=False):
    for name,edit in [('TSOFT.ASM',driver),('TCURSOR.ASM',pointer),
        ('TSOFT.DEF',lambda s:one(s,' LayoutProbe @124',' LayoutProbe @124\n Pc1View @125'))]:
        f=renderer/'EGA'/name
        write(f,edit(read(f)))
    if transaction:
        f=renderer/'EGA'/'TSOFT.ASM'
        write(f,one(read(f),'; Translate a screen argument',
            read(HERE/'WINMOVE.INC')+'\n; Translate a screen argument'))
        f=renderer/'EGA'/'TSOFT.DEF'
        write(f,one(read(f),' Pc1View @125',' Pc1View @125\n Pc1Geometry @126'))
