"""Walk the four Tandy video banks without multiplying for every pan row."""
OLD = """xycr_row:
    mov ax,ss:[bp-2]
    sub ax,hp_top
    mov bx,ax
    and bx,3
    mov cl,13
    shl bx,cl
    mov ss:[bp-10],bx
    shr ax,1
    shr ax,1
    mov dx,160
    mul dx
    mov di,ax
    add di,hp_bytes
    add di,ss:[bp-8]
    and di,01fffh
    or di,bx
    mov cx,ss:[bp-6]
xycr_group:
    movsw
    movsw
    and di,01fffh
    or di,ss:[bp-10]
    loop xycr_group
    inc word ptr ss:[bp-2]
    mov ax,ss:[bp-2]
    cmp ax,ss:[bp-4]
    jb xycr_row
"""

NEW = """    ; DX is the byte within a bank. BX is its 8 KiB bank selector.
    ; Calculate the first address using the same formula as the old loop.
    mov ax,ss:[bp-2]
    sub ax,hp_top
    mov bx,ax
    and bx,3
    mov cl,13
    shl bx,cl
    shr ax,1
    shr ax,1
    mov dx,160
    mul dx
    add ax,hp_bytes
    add ax,ss:[bp-8]
    and ax,01fffh
    mov dx,ax
xycr_row:
    mov di,dx
    or di,bx
    mov cx,ss:[bp-6]
xycr_group:
    movsw
    movsw
    and di,01fffh
    or di,bx
    loop xycr_group
    inc word ptr ss:[bp-2]
    mov ax,ss:[bp-2]
    cmp ax,ss:[bp-4]
    jae xycr_complete
    add bx,2000h
    jns xycr_row
    ; Four consecutive rows share the same offset in their separate banks.
    xor bx,bx
    add dx,160
    and dx,01fffh
    jmp xycr_row
xycr_complete:
"""


def transform(raw):
    text = raw.decode("latin1").replace("\r\n", "\n")
    if text.count(OLD) != 1 or "xycr_complete:" in text:
        raise ValueError("Unexpected HPXY strip-addressing loop")
    return text.replace(OLD, NEW).replace("\n", "\r\n").encode("latin1")
