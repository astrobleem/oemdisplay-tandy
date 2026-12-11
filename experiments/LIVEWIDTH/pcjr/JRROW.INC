; Verify the actual xy_row resolver, not a second address calculation:
; each row must land in the right physical band at its exact byte offset.
; No probe ever returns a far pointer or changes either band.
jr_boot_row proc far
    push bx
    push cx
    push dx
    push si
    push ds
    call xy_row
    mov dx,ds
    mov cx,0400h
    cmp ax,200
    jb jrboot_first
    sub ax,200
    mov cx,0800h
    mov bx,seg shadow_tail
    jmp short jrboot_row_offset
jrboot_first:
    mov bx,seg shadow_bits
jrboot_row_offset:
    cmp dx,bx
    jne jrboot_bad_offset
    mov bx,320
    mul bx
    or dx,dx
    jne jrboot_bad_offset
    cmp si,ax
    jne jrboot_bad_offset
    mov ax,cx
    jmp short jrboot_row_exit
jrboot_bad_offset:
    xor ax,ax
jrboot_row_exit:
    pop ds
    pop si
    pop dx
    pop cx
    pop bx
    retf
jr_boot_row endp

; AX=row, CX=column. Report the actual nibble represented by a single
; pixel in the resolved split shadow, including invisible fixed-mode rows.
jr_boot_ink proc far
    push ds
    call xy_row
    mov bx,cx
    and cx,7
    shr bx,1
    shr bx,1
    shr bx,1
    add si,bx
    mov dl,80h
    shr dl,cl
    ; Match the production presenter packing (planes 0..3 weigh 4,2,1,8).
    xor ax,ax
    test [si],dl
    jz jrboot_p0_clear
    or al,4
jrboot_p0_clear:
    test [si+80],dl
    jz jrboot_p1_clear
    or al,2
jrboot_p1_clear:
    test [si+160],dl
    jz jrboot_p2_clear
    or al,1
jrboot_p2_clear:
    test [si+240],dl
    jz jrboot_p3_clear
    or al,8
jrboot_p3_clear:
    pop ds
    retf
jr_boot_ink endp
