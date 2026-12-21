"""Keep original HPXY cursor rendering, geometry and ownership; accelerate VRAM copies."""

def transform(raw):
    text = raw.decode("latin1").replace("\r\n", "\n")

    def replace(old, new):
        nonlocal text
        if text.count(old) != 1:
            raise ValueError("HPXY cursor anchor mismatch " + old[:60])
        text = text.replace(old, new)

    # Banking is (y & 3) << 13. ROR x3 on a value constrained to 0..3
    # is identical and does not consume CX. y >> 2 fits in AL (0..49).
    replace("""    push bx
    push cx
    push dx
    mov bx,ax
    and bx,3
    mov cl,13
    shl bx,cl
    shr ax,1
    shr ax,1
    mov dx,160
    mul dx
""", """    push bx
    push dx
    mov bx,ax
    and bx,3
    ror bx,1
    ror bx,1
    ror bx,1
    shr ax,1
    shr ax,1
    mov dl,160
    mul dl
""")
    replace("""    pop dx
    pop cx
    pop bx
    ret
tc_scan endp
""", """    pop dx
    pop bx
    ret
tc_scan endp
""")
    # If the exclusive endpoint is at 2000h it is safe: the last
    # byte moved is 1FFFh. Retain the old masked path for any crossing.
    guard = """    mov ax,di
    and ax,01fffh
    add ax,cx
    cmp ax,2000h
"""
    replace("""    cld
tce_byte:
""", """    cld
""" + guard + """    ja tce_byte
    rep movsb
    jmp short tce_copied
tce_byte:
""")
    replace("""    loop tce_byte
    inc bx
""", """    loop tce_byte
tce_copied:
    inc bx
""")
    replace("""    mov cx,tc_save_bytes
tcd_save_byte:
""", """    mov cx,tc_save_bytes
""" + guard + """    ja tcd_save_byte
    push ds
    push es
    push ds
    pop es
    mov ax,0B800h
    mov ds,ax
    xchg si,di
    pushf
    cld
    rep movsb
    popf
    xchg si,di
    pop es
    pop ds
    jmp short tcd_saved_row
tcd_save_byte:
""")
    replace("""    loop tcd_save_byte
    inc bx
""", """    loop tcd_save_byte
tcd_saved_row:
    inc bx
""")
    # Transparent AND=1/XOR=0 pixels can skip the address math and
    # VRAM read-modify-write entirely. The shaded case uses the same
    # packed truth table, with no changes to the saved footprint.
    old = text[text.index("    mov ax,tc_work_x\n    shr ax,1", text.index("tcd_pixel:")):
               text.index("    inc tc_work_x", text.index("tcd_pixel:"))]
    replace(old, """    mov dx,0FF00h
    test tc_and[si],bl
    jnz tcd_and_done
    mov dh,0F0h
tcd_and_done:
    test tc_xor[si],bl
    jz tcd_xor_done
    mov dl,0Fh
tcd_xor_done:
    cmp dx,0FF00h
    je tcd_skip_pixel
    mov ax,tc_work_x
    shr ax,1
    mov di,tc_row_offset
    add di,ax
    and di,01FFFh
    or di,tc_bank
    test tc_work_x,1
    jnz tcd_apply_pixel
    mov cl,4
    ror dh,cl
    shl dl,cl
tcd_apply_pixel:
    mov al,es:[di]
    and al,dh
    xor al,dl
    mov es:[di],al
tcd_skip_pixel:
""")
    return text.replace("\n", "\r\n").encode("latin1")
