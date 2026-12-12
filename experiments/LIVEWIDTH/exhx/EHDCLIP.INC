; Fixed cold SDIB only. BX signed upper clip, clamped at top of range;
; negative and empty intersections remain the caller's job.
eh_dib_right proc near
    cmp bx,320
    jle eh_dib_right_ok
    mov bx,320
eh_dib_right_ok:
    ret
eh_dib_right endp
eh_dib_bottom proc near
    cmp bx,200
    jle eh_dib_bottom_ok
    mov bx,200
eh_dib_bottom_ok:
    ret
eh_dib_bottom endp
; AX x, DX y, CX count; CF set refuses an invalid write. No data writes.
; Do not form x+count (a wrapped count must never pass).
eh_dib_row proc near
    cmp ax,320
    jae eh_dib_deny
    cmp dx,200
    jae eh_dib_deny
    jcxz eh_dib_deny
    push bx
    mov bx,320
    sub bx,ax
    cmp bx,cx
    pop bx
    ret
eh_dib_deny:
    stc
    ret
eh_dib_row endp
