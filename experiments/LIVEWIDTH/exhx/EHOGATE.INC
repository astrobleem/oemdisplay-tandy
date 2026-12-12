; Only the two stock no-op markers retain the original not-implemented -1.
; All possible drawing styles/unknown operations fail without inspecting
; destination, pen, points, or clip. AX is the style, then the result.
eh_fixed_output proc near
    cmp ax,80
    je eh_output_marker
    cmp ax,81
    je eh_output_marker
    xor ax,ax
    ret
eh_output_marker:
    mov ax,0ffffh
    ret
eh_fixed_output endp
