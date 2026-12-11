; Private .8086 candidate for a conventional two-ink CGA 320/640 presenter.
; Row staging only: no I/O, no USER/GDI cache mutation, no mode changes.
; DS:SI = the full 80-byte canonical monochrome row (MSB first).
; ES:DI = one 80-byte native scanout row, preflighted by the caller.
; BX = 320 (BIOS 04h, indices 0 and 3 only) or 640 (BIOS 06h, indices 0/1).
; On invalid width, leave output unchanged and return AX=0; success AX=1.
; Caller must independently prove B800 aperture and active BIOS/CRTC mode.
CgaTwoInkRow proc near
    pushf
    push bx
    push cx
    push dx
    push si
    push di
    cld
    cmp bx,640
    je c2_direct
    cmp bx,320
    jne c2_refuse
    mov cx,40
c2_expand:
    lodsb
    mov dl,al
    xor ax,ax
    mov dh,8
c2_bit:
    add ax,ax
    add ax,ax
    shl dl,1
    jnc c2_zero
    or ax,3
c2_zero:
    dec dh
    jnz c2_bit
    xchg al,ah                ; output MSB group, then LSB group
    stosw
    loop c2_expand
    jmp short c2_ok
c2_direct:
    mov cx,40
    rep movsw
c2_ok:
    mov ax,1
    jmp short c2_done
c2_refuse:
    xor ax,ax
c2_done:
    pop di
    pop si
    pop dx
    pop cx
    pop bx
    popf
    ret
CgaTwoInkRow endp
