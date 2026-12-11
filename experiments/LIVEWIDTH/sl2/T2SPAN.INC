t2_span_guard macro skip,target
    local ok
    skip ok
    jmp target
ok:
endm
; Opt-in Video II span writer. Called only with a live T2RESV reservation.
; AX = hardware width, DX = row (0..199), SI = first shadow byte-column,
; BX = number of byte-columns; DS = canonical 64 KB four-plane shadow.
; In BOTH modes the shadow keeps its original 80-byte plane stride.
; Clips the right edge before touching VRAM. CF=1 on invalid start or mode.
; This procedure never changes the screen mode or touches a port.
t2_span proc near
    push es
    push bp
    push si
    push di
    push bx
    push dx
    push cx
    cmp dx,200
    t2_span_guard jb,t2sp_bad
    mov bp,80
    cmp ax,640
    je t2sp_width
    mov bp,40
    cmp ax,320
    je t2sp_width
    mov bp,20
    cmp ax,160
    t2_span_guard je,t2sp_bad
t2sp_width:
    cmp si,bp
    t2_span_guard jb,t2sp_bad
    sub bp,si
    cmp bx,bp
    jbe t2sp_clip
    mov bx,bp
t2sp_clip:
    or bx,bx
    t2_span_guard jnz,t2sp_ok
    mov bp,ax
    mov di,si
    shl di,1
    shl di,1                      ; four packed bytes per eight pixels
    push dx
    mov ax,320
    mul dx                        ; row * (4 planes * 80)
    add si,ax
    pop dx
    cmp bp,640
    jne t2sp_low
    add di,ax
    mov ax,0a000h
    jmp short t2sp_copy
t2sp_low:
    cmp bp,160
    jne t2sp_four
    mov ax,dx
    and ax,1                      ; mode 08h: TWO 8KiB banks
    mov cl,13
    shl ax,cl
    add di,ax
    mov ax,dx
    shr ax,1
    mov cx,80                     ; 160 4bpp pixels / 2
    jmp short t2sp_bankrow
t2sp_four:
    mov ax,dx
    and ax,3                      ; 4 x 8 KiB bank
    mov cl,13
    shl ax,cl
    add di,ax
    mov ax,dx
    shr ax,1
    shr ax,1
    mov cx,160                    ; packed row width, NOT shadow stride
t2sp_bankrow:
    mul cx
    add di,ax
    mov ax,0b800h
t2sp_copy:
    mov es,ax
    cld
    t2_row                         ; exact fixed driver R,G,B,I conversion
t2sp_ok:
    clc
    jmp short t2sp_done
t2sp_bad:
    stc
t2sp_done:
    pop cx
    pop dx
    pop bx
    pop di
    pop si
    pop bp
    pop es
    ret
t2_span endp
