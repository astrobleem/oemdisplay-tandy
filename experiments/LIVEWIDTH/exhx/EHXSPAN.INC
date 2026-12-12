; Private mathematical witness only: the renderer does not call this.
; AX row (must be 0..199), BX/CX signed group interval [left,right).
; CF clear: AX first byte offset in main band plane 0; CX group count.
; The other planes add 80,160,240 to AX. BX and DX are scratch.
; CF set: AX=CX=0, no span, no memory or video access.
eh_fixed_span proc near
    cmp ax,200
    jae eh_span_no
    or cx,cx
    jle eh_span_no
    cmp bx,40
    jge eh_span_no
    or bx,bx
    jge eh_span_left
    xor bx,bx
eh_span_left:
    cmp cx,40
    jle eh_span_right
    mov cx,40
eh_span_right:
    sub cx,bx
    jle eh_span_no
    mov dx,320
    mul dx
    add ax,bx
    clc
    ret
eh_span_no:
    xor ax,ax
    xor cx,cx
    stc
    ret
eh_fixed_span endp
