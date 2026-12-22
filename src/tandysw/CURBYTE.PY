#!/usr/bin/env python3
"""Batch monochrome cursor masks into packed Tandy pixels."""

from pathlib import Path

WIDTH = {'320x200x16': 320, '160x200x16': 160, '320x200x4': 320, '640x200x4': 640, '640x200x2': 640}
MASK_STORAGE = """
    tc_rowa         db 5 dup (0FFh)
    tc_rowx         db 5 dup (0)
    tc_exa          db 20 dup (0FFh)
    tc_exx          db 20 dup (0)
    tc_keep         db 4 dup (0)
    tc_nib          dw 00000h,00F00h,0F000h,0FF00h,0000Fh,00F0Fh,0F00Fh,0FF0Fh
                    dw 000F0h,00FF0h,0F0F0h,0FFF0h,000FFh,00FFFh,0F0FFh,0FFFFh
"""
LOAD_MASKS = """
; ES:SI = caller's AND plane then XOR plane, tc_stride bytes per row.
tc_load proc near
    cld
    mov di,offset tc_and
    mov ax,0FFFFh
    call tc_plane
    mov di,offset tc_xor
    xor ax,ax
    call tc_plane
    mov cx,tc_width
    xor bx,bx
tcl_keep:
    xor al,al
    or cx,cx
    jle tcl_store
    mov al,0FFh
    cmp cx,8
    jge tcl_store
    push cx
    mov dl,cl
    mov cl,8
    sub cl,dl
    shl al,cl
    pop cx
tcl_store:
    mov tc_keep[bx],al
    sub cx,8
    inc bx
    cmp bx,4
    jb tcl_keep
    ; Mask padding without trimming the Windows shape dimensions. This keeps
    ; the existing save/restore footprint and hotspot contract.
    xor si,si
    mov cx,tc_height
tcl_row:
    xor bx,bx
tcl_byte:
    mov al,tc_keep[bx]
    mov ah,al
    not ah
    or tc_and[si],ah
    and tc_xor[si],al
    inc si
    inc bx
    cmp bx,4
    jb tcl_byte
    loop tcl_row
    ret
tc_load endp

; AX = padding fill, DI = 128-byte destination plane.
tc_plane proc near
    mov dx,ax
    mov bx,tc_height
tcp_row:
    mov [di],dx
    mov [di+2],dx
    mov cx,tc_stride
    push di
tcp_byte:
    mov al,es:[si]
    mov [di],al
    inc si
    inc di
    loop tcp_byte
    pop di
    add di,4
    dec bx
    jnz tcp_row
    ret
tc_plane endp

"""
DRAW_ROW = """tcd_row:
    mov ax,tc_work_y
    sub ax,tc_origin_y
    shl ax,1
    shl ax,1
    mov si,ax
    mov ax,word ptr tc_and[si]
    mov dx,word ptr tc_and[si+2]
    mov bx,word ptr tc_xor[si]
    mov cx,word ptr tc_xor[si+2]
    mov di,ax
    and di,dx
    inc di
    jnz tcd_opaque
    mov di,bx
    or di,cx
    jnz tcd_opaque
    jmp tcd_next_row
tcd_opaque:
    mov word ptr tc_rowa,ax
    mov word ptr tc_rowa+2,dx
    mov tc_rowa+4,0FFh
    mov word ptr tc_rowx,bx
    mov word ptr tc_rowx+2,cx
    mov tc_rowx+4,0
    test tc_origin_x,1
    jz tcd_aligned
    stc
    rcr tc_rowa,1
    rcr tc_rowa+1,1
    rcr tc_rowa+2,1
    rcr tc_rowa+3,1
    rcr tc_rowa+4,1
    clc
    rcr tc_rowx,1
    rcr tc_rowx+1,1
    rcr tc_rowx+2,1
    rcr tc_rowx+3,1
    rcr tc_rowx+4,1
tcd_aligned:
    xor si,si
    xor di,di
    mov cl,4            ; shift high nibble down
tcd_expand:
    mov al,tc_rowa[si]
    mov bl,al
    xor bh,bh
    shr bl,cl
    shl bx,1
    mov dx,tc_nib[bx]
    mov word ptr tc_exa[di],dx
    and ax,000Fh
    shl ax,1
    mov bx,ax
    mov dx,tc_nib[bx]
    mov word ptr tc_exa[di+2],dx
    mov al,tc_rowx[si]
    mov bl,al
    xor bh,bh
    shr bl,cl
    shl bx,1
    mov dx,tc_nib[bx]
    mov word ptr tc_exx[di],dx
    and ax,000Fh
    shl ax,1
    mov bx,ax
    mov dx,tc_nib[bx]
    mov word ptr tc_exx[di+2],dx
    add di,4
    inc si
    cmp si,5
    jb tcd_expand
    mov ax,tc_work_y
    call tc_scan
    add di,tc_save_xbyte
    mov ax,tc_origin_x
    sar ax,1
    mov si,tc_save_xbyte
    sub si,ax
    mov cx,tc_save_bytes
tcd_put:
    mov ah,tc_exa[si]
    mov al,tc_exx[si]
    cmp ax,0FF00h
    je tcd_skip
    and ah,es:[di]
    xor al,ah
    mov es:[di],al
tcd_skip:
    inc si
    inc di
    loop tcd_put
"""


def cga_row():
    """Two-bit pixels, four per byte, with up to three alignment shifts."""
    storage = MASK_STORAGE.split("    tc_nib", 1)[0]
    spread = [sum(3 << (2*i) for i in range(4) if n & (1 << i)) for n in range(16)]
    storage += "    tc_nib db " + ",".join(f"0{n:02X}h" for n in spread) + "\n"
    alignment = DRAW_ROW[DRAW_ROW.index("    test tc_origin_x,1"):DRAW_ROW.index("tcd_aligned:")]
    shifted = alignment[alignment.index("    stc"):]
    row = DRAW_ROW.replace(alignment,
        "    mov cx,tc_origin_x\n    and cx,3\n    jz tcd_aligned\ntcd_shift:\n" +
        shifted + "    loop tcd_shift\n")
    for reg in ("a", "x"):
        row = row.replace(f"    shl bx,1\n    mov dx,tc_nib[bx]\n    mov word ptr tc_ex{reg}[di],dx",
                          f"    mov dl,tc_nib[bx]\n    mov tc_ex{reg}[di],dl")
        row = row.replace(f"    shl ax,1\n    mov bx,ax\n    mov dx,tc_nib[bx]\n    mov word ptr tc_ex{reg}[di+2],dx",
                          f"    mov bx,ax\n    mov dl,tc_nib[bx]\n    mov tc_ex{reg}[di+1],dl")
    row = row.replace("    add di,4", "    add di,2")
    row = row.replace("    sar ax,1", "    sar ax,1\n    sar ax,1")
    return storage, row


def wide_row(paired):
    """One aligned mask byte per 8 pixels; mode 0Ah applies it to both planes."""
    storage = MASK_STORAGE.split("    tc_exa", 1)[0] + "    tc_keep db 4 dup (0)\n"
    before = DRAW_ROW.split("    test tc_origin_x,1", 1)[0]
    before += """    mov cx,tc_origin_x
    and cx,7
    jz tcd_aligned
tcd_shift:
    stc
    rcr tc_rowa,1
    rcr tc_rowa+1,1
    rcr tc_rowa+2,1
    rcr tc_rowa+3,1
    rcr tc_rowa+4,1
    clc
    rcr tc_rowx,1
    rcr tc_rowx+1,1
    rcr tc_rowx+2,1
    rcr tc_rowx+3,1
    rcr tc_rowx+4,1
    loop tcd_shift
tcd_aligned:
    mov ax,tc_work_y
    call tc_scan
    add di,tc_save_xbyte
    mov ax,tc_origin_x
    sar ax,1
    sar ax,1
    sar ax,1
    mov si,tc_save_xbyte
"""
    if paired:
        before += "    shr si,1\n"
    row = before + """    sub si,ax
    mov cx,tc_save_bytes
"""
    if paired:
        row += "    shr cx,1\n"
    row += """tcd_composite:
    mov ah,tc_rowa[si]
    mov al,tc_rowx[si]
    cmp ax,0FF00h
    je tcd_skip
"""
    if paired:
        row += """    mov dx,es:[di]
    and dl,ah
    and dh,ah
    xor dl,al
    xor dh,al
    mov es:[di],dx
tcd_skip:
    inc si
    add di,2
"""
    else:
        row += """    and ah,es:[di]
    xor al,ah
    mov es:[di],al
tcd_skip:
    inc si
    inc di
"""
    return storage, row + "    loop tcd_composite\n"


def replace_span(text, first, last, replacement):
    if text.count(first) != 1:
        raise ValueError('unexpected cursor source layout: ' + first.strip())
    start = text.index(first)
    stop = text.index(last, start + len(first))
    return text[:start] + replacement + text[stop:]


def port(renderer, mode):
    """Apply after the historical fixed-mode cursor retention pass."""
    if mode not in WIDTH:
        return False
    path = Path(renderer) / 'EGA/TCURSOR.ASM'
    text = path.read_bytes().decode('latin1').replace('\r\n', '\n')
    if 'tc_load proc' in text or text.count(f'    cmp tc_right,{WIDTH[mode]}\n') != 1:
        raise ValueError('expected an unmodified fixed packed cursor')
    packed_cga = mode == '320x200x4'
    if packed_cga and '    mov bh,3\n' not in text:
        raise ValueError('expected exact four-color cursor pixel mask')
    if WIDTH[mode] == 640:
        paired = mode == '640x200x4'
        witness = '    mov es:[di],ax\n' if paired else '    mov bh,1\n'
        if witness not in text:
            raise ValueError('unexpected wide cursor physical layout')
        storage, row = wide_row(paired)
    else:
        storage, row = cga_row() if packed_cga else (MASK_STORAGE, DRAW_ROW)
    text = replace_span(text, '    tc_row_offset ', '    tc_work_y ', '')
    # Keep the large zero-only XOR/saved buffers at the end of the data.
    marker = '    tc_xor          db 128 dup (0)\n'
    if text.count(marker) != 1:
        raise ValueError('unexpected cursor data layout')
    text = text.replace(marker, storage[1:] + marker)
    text = replace_span(text, '; Restore only', 'tc_erase proc', LOAD_MASKS[1:] + '; Restore only the byte rectangle saved under the previous cursor.\n')
    text = replace_span(text, 'tcd_row:\n', 'tcd_next_row:\n', row)
    text = replace_span(text, 'tcset_valid11:\n', '    mov tc_have,1\n',
                        'tcset_valid11:\n    mov tc_hot_y,ax\n'
                        '    add si,size cursorShape\n    call tc_load\n')
    path.write_bytes(text.replace('\n', '\r\n').encode('latin1'))
    return True
