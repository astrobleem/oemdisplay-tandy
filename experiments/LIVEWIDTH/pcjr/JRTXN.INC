; Private test shell ONLY. No firmware or aperture changes. The PCjr
; page and split shadow are never replaced. All dimensions below are
; the driver-owned logical rectangle, never an externally borrowed pointer.
jrt_need macro good,bad
local accept
    good accept
    jmp bad
accept:
endm

cProc JrCommitShape,<FAR,PUBLIC,WIN,PASCAL>,<bx,cx,dx,si,di,es>
    parmW width
    parmW height
    parmW leftpx
    parmW toppx
    localW beforeW
    localW beforeH
    localW beforeX
    localW beforeY
cBegin
    cmp width,320
    jne jrt_full
    cmp height,200
    jrt_need je,jrt_fail
    cmp leftpx,0
    jrt_need je,jrt_fail
    cmp toppx,0
    jrt_need je,jrt_fail
    jmp short jrt_pre
jrt_full:
    cmp width,640
    jrt_need je,jrt_fail
    cmp height,400
    jrt_need je,jrt_fail
    cmp leftpx,320
    jrt_need jbe,jrt_fail
    test leftpx,7
    jrt_need jz,jrt_fail
    cmp toppx,200
    jrt_need jbe,jrt_fail
    test toppx,3
    jrt_need jz,jrt_fail
jrt_pre:
    ; DOS arena + BDA admission occurs before changing any state. The
    ; partially changed interval uses only the direct BDA pure reader.
    call jr_boot_surface
    cmp ax,1
    jrt_need je,jrt_fail
    cmp xy_copy_mode,0
    jrt_need je,jrt_fail
    cmp hp_enabled,0
    jrt_need je,jrt_fail
    mov ax,jr_boot_w
    mov beforeW,ax
    mov ax,jr_boot_h
    mov beforeH,ax
    mov ax,hp_left
    mov beforeX,ax
    mov ax,hp_top
    mov beforeY,ax
    mov ax,width
    mov bx,height
    call jrt_latch
    mov ax,320
    call jr_page
    cmp ax,1800h
    jne jrt_restore_no_draw
    mov ax,leftpx
    mov dx,toppx
    call hp_set
    mov ax,320
    call jr_page
    cmp ax,1800h
    jne jrt_restore_no_draw
    mov ax,hp_left
    cmp ax,leftpx
    jne jrt_restore_draw
    mov ax,hp_top
    cmp ax,toppx
    jne jrt_restore_draw
    mov ax,1
    jmp short jrt_done
jrt_restore_draw:
    mov ax,beforeW
    mov bx,beforeH
    call jrt_latch
    mov ax,beforeX
    mov dx,beforeY
    call hp_set
    jmp short jrt_fail
jrt_restore_no_draw:
    ; Never repaint against a no-longer-validated page.
    mov ax,beforeW
    mov bx,beforeH
    call jrt_latch
    mov ax,beforeX
    mov hp_left,ax
    mov ax,beforeY
    mov hp_top,ax
jrt_fail:
    xor ax,ax
jrt_done:
cEnd

jrt_latch proc near
    pushf
    cli
    mov jr_boot_w,ax
    mov jr_boot_h,bx
    mov shadow_device.bmWidth,ax
    mov shadow_device.bmHeight,bx
    popf
    ret
jrt_latch endp
