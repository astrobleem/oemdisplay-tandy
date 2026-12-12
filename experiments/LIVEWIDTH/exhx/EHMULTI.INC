; Independent scratch-only composition, never called by TOutput.
; DS:SI: caller-owned initialized input, CX records (including Y header),
; DX bytes, AX ink, ES:0 an owned 64000-byte band disjoint from the active
; stack and not a framebuffer. Caller proves both allocations/readability.
; Copy bounded input to local stack, then validate every copied interval
; before the first store to scratch. CF signals refusal. Preserve all regs
; and the incoming direction flag. No runtime guard over unknown far memory.
eh_fixed_multi proc near
    push bp
    mov bp,sp
    sub sp,260
    push ax
    push bx
    push cx
    push dx
    push si
    push di
    push ds
    push es
    pushf
    cmp ax,15
    ja eh_multi_refuse
    cmp cx,2
    jb eh_multi_refuse
    cmp cx,64
    ja eh_multi_refuse
    mov bx,cx
    shl bx,1
    shl bx,1
    cmp bx,dx
    jne eh_multi_refuse
    dec bx
    add bx,si
    jc eh_multi_refuse
    mov bx,es
    or bx,bx
    jz eh_multi_refuse
    mov [bp-2],ax
    mov [bp-4],cx
    push es
    push ss
    pop es
    lea di,[bp-260]
    mov cx,dx
    shr cx,1
    cld
    rep movsw
    pop es
    push ss
    pop ds
    lea si,[bp-260]
    mov cx,[bp-4]
    call eh_fixed_scanlist
    jc eh_multi_refuse
    mov ax,[si+2]
    mov di,cx
    dec di
    add si,4
eh_multi_next:
    mov bx,[si]
    mov cx,[si+2]
    mov dx,[bp-2]
    call eh_fixed_solid
    ; Identical per-span preconditions are now fixed in private storage.
    jc eh_multi_refuse
    add si,4
    dec di
    jnz eh_multi_next
    popf
    clc
    jmp short eh_multi_restore
eh_multi_refuse:
    popf
    stc
eh_multi_restore:
    pop es
    pop ds
    pop di
    pop si
    pop dx
    pop cx
    pop bx
    pop ax
    mov sp,bp
    pop bp
    ret
eh_fixed_multi endp
