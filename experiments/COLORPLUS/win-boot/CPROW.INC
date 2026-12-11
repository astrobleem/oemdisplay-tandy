; Read the actual presenter's row address, never expose a raw address.
; Validate both band identity and the 320-byte scan layout through xy_row.
cp_probe_row proc far
    push bx
    push cx
    push dx
    push si
    push ds
    mov bx,ax
    call xy_row
    mov dx,ds
    mov cx,0400h
    mov ax,bx
    cmp ax,200
    jb cpr_first
    sub ax,200
    mov cx,0800h
    mov bx,seg shadow_tail
    jmp short cpr_offset
cpr_first:
    mov bx,seg shadow_bits
cpr_offset:
    cmp dx,bx
    jne cpr_bad
    mov bx,320
    mul bx
    or dx,dx
    jne cpr_bad
    cmp si,ax
    jne cpr_bad
    mov ax,cx
    jmp short cpr_exit
cpr_bad:
    xor ax,ax
cpr_exit:
    pop ds
    pop si
    pop dx
    pop cx
    pop bx
    retf
cp_probe_row endp
