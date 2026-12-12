; Input is an already copied, caller-owned near buffer (DS:SI), CX pair
; records including the Y header, DX exact bytes. This does not prove
; ownership/readability of a caller-supplied far pointer.
; Result CF=0 for a bounded non-overlapping scan list; CF=1 refusal.
; No graphics or caller data writes; preserve all registers and segments.
eh_fixed_scanlist proc near
    push ax
    push bx
    push cx
    push dx
    push si
    cmp cx,2
    jb eh_scan_deny
    cmp cx,64
    ja eh_scan_deny
    mov ax,cx
    shl ax,1
    shl ax,1
    cmp ax,dx
    jne eh_scan_deny
    dec ax
    add ax,si
    jc eh_scan_deny
    cmp word ptr [si+2],200
    jae eh_scan_deny
    add si,4
    dec cx
    xor bx,bx
eh_scan_next:
    mov ax,[si]
    cmp ax,bx
    jb eh_scan_deny
    mov dx,[si+2]
    cmp ax,dx
    jae eh_scan_deny
    cmp dx,320
    ja eh_scan_deny
    mov bx,dx
    add si,4
    loop eh_scan_next
    clc
    jmp short eh_scan_done
eh_scan_deny:
    stc
eh_scan_done:
    pop si
    pop dx
    pop cx
    pop bx
    pop ax
    ret
eh_fixed_scanlist endp
