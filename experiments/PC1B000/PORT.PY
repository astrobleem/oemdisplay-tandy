"""Stage the explicit Olivetti PC1 B000 profile over the private live-width base.

The Windows drawing surface and device bitmaps stay at four bit planes.
Only the output converter and pointer save-under change at a mode switch.
"""
from pathlib import Path
# BGRI physical indices. RGB333 approximation of the conventional RGBI palette.
# The yellow/brown entry is deliberately brown; intensity black is dark gray.
PALETTE = ((0,0,0),(0,0,5),(0,5,0),(0,5,5),
           (5,0,0),(5,0,5),(5,2,0),(5,5,5),
           (2,2,2),(2,2,7),(2,7,2),(2,7,7),
           (7,2,2),(7,2,7),(7,7,2),(7,7,7))

def palette_bytes():
    return bytes(v for r,g,b in PALETTE for v in (r,(g<<4)|b))

def read(path):
    return Path(path).read_bytes().replace(b'\r\n',b'\n').decode('latin1')

def write(path,text):
    Path(path).write_bytes(text.replace('\r\n','\n').replace('\n','\r\n').encode('latin1'))

def once(text,old,new):
    if text.count(old)!=1:
        raise ValueError('PC1 staging anchor mismatch: '+repr(old))
    return text.replace(old,new)

def init_asm():
    values=','.join('%03xh'%v for v in palette_bytes())
    return """
; V6355D hardware transaction. BIOS initializes CGA timing first. No writes to
; Yamaha timing/centering registers 64h..67h: preserve monitor calibration.
; All ports require DX: an immediate OUT would truncate 03DDh to DDh.
; RGB333 applies to analog RGB/SCART. Digital RGBI remains fixed 16 colors.
yam_palette db VALUES
YamEnter proc near
    pushf
    push ax
    push bx
    push cx
    push dx
    push si
    push di
    push bp
    push ds
    push es
    mov ax,0004h
    push ds
    int 10h
    pop ds
    cli
    mov dx,03d8h
    mov al,00ah
    cmp live_active,320
    je PC1Mode
    or al,040h
PC1Mode:
    out dx,al
    mov dx,03d9h
    mov al,030h
    cmp live_active,320
    je PC1Color
    xor al,al
PC1Color:
    out dx,al
    mov dx,03ddh
    mov al,040h
    out dx,al
    mov dx,03deh
    mov si,offset yam_palette
    mov cx,32
YamPaletteLoop:
    mov al,cs:[si]
    out dx,al
    inc si
    loop YamPaletteLoop
    mov dx,03ddh
    mov al,080h
    out dx,al
    pop es
    pop ds
    pop bp
    pop di
    pop si
    pop dx
    pop cx
    pop bx
    pop ax
    popf
    ret
YamEnter endp

; Close any extended transaction, then BIOS restores the saved ordinary mode.
; Preserve FLAGS, including a caller which entered with interrupts disabled.
YamLeave proc near
    pushf
    push ax
    push dx
    cli
    mov dx,03ddh
    mov al,080h
    out dx,al
    pop dx
    pop ax
    popf
    ret
YamLeave endp
""".replace('VALUES',values)

def replace_block(s,start,end,body):
    if s.count(start)!=1:
        raise ValueError('PC1 block not unique: '+repr(start))
    a=s.index(start)
    b=s.index(end,a)
    return s[:a]+body+s[b:]

def raster(s):
    if s.count('    jmp span_group')!=1:
        raise ValueError('Unexpected packed span loop')
    s=replace_block(s,'FlushRows label near','FlushShadow endp','''FlushRows label near
    push cx
    push dx
    xor cx,cx
    mov dx,live_active
    call FlushSpan
    pop dx
    pop cx
    ret
''')
    s=replace_block(s,'    mov word ptr [bp-10],3','span_row:', '''    mov ax,live_active
    mov [bp-10],ax
    mov ax,seg shadow_bits
    mov ds,ax
    mov ax,0b000h
    mov es,ax
''')
    s=replace_block(s,'    mov ax,[bp-2]\n    and ax,[bp-10]','span_group:', '''    ; Both formats use 80 bytes/line, even/odd 8K banks.
    mov ax,[bp-2]
    and ax,1
    mov cl,13
    shl ax,cl
    mov di,ax
    mov ax,[bp-2]
    shr ax,1
    mov cx,80
    mul cx
    add di,ax
    mov ax,[bp-6]
    shl ax,1
    cmp word ptr [bp-10],320
    jne pc1_packed
    jmp pc1_four
pc1_packed:
    shl ax,1
    add di,ax
    mov cx,[bp-8]
''')
    return once(s,'    jz span_next\n    jmp span_group\nspan_next:', '''    jz pc1_packed_done
    jmp span_group
pc1_packed_done:
    jmp span_next
pc1_four:
    add di,ax
    mov cx,[bp-8]
pc1_four_group:
    ; 03d9h=30h: black, bright cyan, bright magenta, white.
    ; Map red and green to the high and low bits. Bright blue
    ; alone would become black: use white to retain contrast.
    mov dh,[si]
    mov ah,[si+40]
    mov dl,dh
    or dl,ah
    not dl
    and dl,[si+80]
    and dl,[si+120]
    or dh,dl
    or ah,dl
    rept 2
      xor al,al
      rept 4
        shl dh,1
        rcl al,1
        shl ah,1
        rcl al,1
      endm
      stosb
    endm
    inc si
    loop pc1_four_group
span_next:''')

def driver(s):
    s=once(s,'boot_width_section db "Tandy Width"','boot_width_section db "PC1 Width"')
    s=once(s,'cProc TEnable,',init_asm()+'\ncProc TEnable,')
    s=once(s,'enable_device:\n','''enable_device:
    cmp enabled_flag,0
    je pc1_enable
    mov ax,live_active
    cmp ax,live_width
    je pc1_enable
    xor ax,ax
    jmp enable_done
pc1_enable:
''')
    s=replace_block(s,'    mov old_mode,al','    mov ax,seg shadow_bits','''    mov old_mode,al
    call YamEnter
''')
    s=once(s,'    inc live_disables\n    mov enabled_flag,0','''    inc live_disables
    cmp enabled_flag,0
    je disable_done
    mov enabled_flag,0
    call YamLeave''')
    s=once(s,'    cmp ax,10\n    jb lp_width','''    cmp ax,0
    je lp_width
    cmp ax,18
    je pc1_mode
    cmp ax,19
    je pc1_id
    cmp ax,22
    je pc1_depth
    cmp ax,10
    jb pc1_refuse''')
    s=once(s,'    jae lp_width','    jae pc1_refuse')
    s=once(s,'lp_set: mov live_width,ax\nlp_done:', '''lp_set: mov live_width,ax
    jmp short lp_done
pc1_id:
    mov ax,5031h
    jmp short lp_done
pc1_mode:
pc1_depth:
    cmp enabled_flag,0
    je pc1_refuse
    push es
    mov bx,40h
    mov es,bx
    cmp byte ptr es:[49h],4
    pop es
    jne pc1_refuse
    cmp ax,22
    jne pc1_active
    mov ax,4
    cmp live_active,160
    je lp_done
    mov ax,2
    jmp short lp_done
pc1_active:
    mov ax,live_active
    jmp short lp_done
pc1_refuse:
    xor ax,ax
lp_done:''')
    return raster(s)

def pointer(s):
    if s.count('    mov ax,0B800h')!=2:
        raise ValueError('Unexpected cursor video segment')
    s=once(s,'    cmp live_active,160\n    jne tcs_09\n','')
    s=replace_block(s,'    jmp short tcs_multiply','    mul dx\n','')
    s=s.replace('0B800h','0B000h')
    s=once(s,'    mov ax,tc_left\n    shr ax,1','''    mov cl,1
    cmp live_active,160
    je pc1_left
    inc cl
pc1_left:
    mov ax,tc_left
    shr ax,cl''')
    s=once(s,'    dec bx\n    shr bx,1','    dec bx\n    shr bx,cl')
    s=once(s,'    mov ax,tc_work_x\n    shr ax,1','''    mov ax,tc_work_x
    cmp live_active,160
    je pc1_nibble
    call pc1_pair
    jmp pc1_next
pc1_nibble:
    shr ax,1''')
    s=once(s,'    inc tc_work_x','pc1_next:\n    inc tc_work_x')
    return once(s,'tc_scan endp','''tc_scan endp

; SI is mask offset, BL bit within mask, AX absolute pixel X.
pc1_pair proc near
    mov cx,ax
    shr ax,1
    shr ax,1
    mov di,tc_row_offset
    add di,ax
    not cl
    and cl,3
    shl cl,1
    mov dh,3
    shl dh,cl
    mov dl,es:[di]
    test tc_and[si],bl
    jnz pc1_xor
    not dh
    and dl,dh
    not dh
pc1_xor:
    test tc_xor[si],bl
    jz pc1_write
    xor dl,dh
pc1_write:
    mov es:[di],dl
    ret
pc1_pair endp''')

def controller(s):
    if s.count('    probe(width);')!=1 or s.count('bios==(want==320?9:8)')!=2:
        raise ValueError('Unexpected controller transition')
    s=once(s,'Our private driver selects BIOS 08h (160px) or 09h (320px) at physical Enable.',
           'PC1: BIOS mode 4 plus V6355 bit 6 at 160. The BDA alone cannot distinguish these.')
    s=replace_block(s,'    unsigned off = width==160','\n}', '''    unsigned off = (y&1)*8192 + (y/2)*80 + (width==160?x/2:x/4);
    unsigned char FAR *v=(unsigned char FAR *)0xb0000000L;
    if(width==320)return (v[off]>>((3-(x&3))*2))&3;
    return (x&1)?(v[off]&15):(v[off]>>4);''')
    s=s.replace('0xb8000000L','0xb0000000L').replace('32768U','16384U').replace('32768L','16384L')
    s=s.replace('bios==(want==320?9:8)','bios==4 && pc1mode(want)')
    s=once(s,'biosmode==(expected==160?8:9)','biosmode==4 && pc1mode(expected)')
    s=once(s,'static CYCLE disableOEM,enableOEM;', '''static CYCLE disableOEM,enableOEM;
static int near pc1mode(int w)
{
    return (w==160 || w==320) && probe(19)==0x5031 && probe(18)==w &&
           probe(22)==(w==160?4:2);
}''')
    s=once(s,'    probe(width);\n    disableOEM();\n    enableOEM();','''    if(probe(width)!=width){busy=0;return 0;}
    disableOEM();
    enableOEM();
    if(!pc1mode(width)){
        probe(old);
        disableOEM();
        enableOEM();
        if(!pc1mode(old))PostQuitMessage(1);
        busy=0;
        return 0;
    }''')
    s=once(s,'    if(!probe || !query || !enableOEM || !disableOEM ||',
        '    if(!probe || !query || !enableOEM || !disableOEM || !pc1mode(homeWidth) ||')
    s=replace_block(s,'    if(prev ||','    appInst=ins;', '''    if(prev || (*cmd && lstrcmpi(cmd,"/PANEL") && lstrcmpi(cmd,"/KEEP")))return 0;
    keepWidth=!lstrcmpi(cmd,"/KEEP");
    standalone=keyMode=1;
''')
    return (s.replace('Tandy Width','PC1 Width').replace('matching Tandy driver','matching PC1 B000 driver')
            .replace('Now: 320 x 200','320 x 200 / 4 colors').replace('Now: 160 x 200','160 x 200 / 16 colors'))

def stage(renderer,panel=None):
    for name,fn in [('TSOFT.ASM',driver),('TCURSOR.ASM',pointer),
                    ('TSOFT.DEF',lambda s:once(s,'Tandy 320x200 16-color software raster','PC1 B000 live 160/16 and 320/4'))]:
        path=renderer/'EGA'/name
        s=fn(read(path))
        if '0b800h' in s.lower():raise ValueError('Wrong video aperture')
        write(path,s)
    if panel is not None:
        p=panel/'WINVIEW.C'
        s=controller(read(p))
        if '0xb800' in s.lower():raise ValueError('Wrong controller aperture')
        write(p,s)
