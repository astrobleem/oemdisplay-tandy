; Test-shell private dimension change. Same native B800 timing and
; 64,000-byte shadow. This never uses BIOS to re-enter graphics.
ylt_need macro good,bad
local ok
    good ok
    jmp bad
ok:
endm

cProc YamCommitShape,<FAR,PUBLIC,WIN,PASCAL>,<bx,cx,dx,si,di,es>
    parmW width
    parmW height
    parmW newx
    parmW newy
    localW oldw
    localW oldh
    localW oldx
    localW oldy
cBegin
    cmp yp_live,1
    ylt_need je,ylt_fail
    cmp enabled_flag,0
    ylt_need jne,ylt_fail
    call yp_mode
    cmp ax,0b800h
    ylt_need je,ylt_fail
    mov ax,yp_w
    mov bx,yp_h
    cmp shadow_device.bmWidth,ax
    ylt_need je,ylt_fail
    cmp shadow_device.bmHeight,bx
    ylt_need je,ylt_fail
    cmp word ptr shadow_device.bmBits,offset shadow_bits
    ylt_need je,ylt_fail
    mov cx,seg shadow_bits
    cmp word ptr shadow_device.bmBits+2,cx
    ylt_need je,ylt_fail
    cmp ax,160
    jne ylt_old_full
    cmp bx,200
    ylt_need je,ylt_fail
    cmp yp_left,0
    ylt_need je,ylt_fail
    cmp yp_top,0
    ylt_need je,ylt_fail
    jmp short ylt_old_ok
ylt_old_full:
    cmp ax,320
    ylt_need je,ylt_fail
    cmp bx,400
    ylt_need je,ylt_fail
    cmp yp_left,160
    ylt_need jbe,ylt_fail
    cmp yp_top,200
    ylt_need jbe,ylt_fail
    test yp_left,7
    ylt_need jz,ylt_fail
    test yp_top,3
    ylt_need jz,ylt_fail
ylt_old_ok:
    mov oldw,ax
    mov oldh,bx
    mov ax,yp_left
    mov oldx,ax
    mov ax,yp_top
    mov oldy,ax
    mov ax,width
    mov bx,height
    cmp ax,160
    jne ylt_full
    cmp bx,200
    ylt_need je,ylt_fail
    cmp newx,0
    ylt_need je,ylt_fail
    cmp newy,0
    ylt_need je,ylt_fail
    jmp short ylt_apply
ylt_full:
    cmp ax,320
    ylt_need je,ylt_fail
    cmp bx,400
    ylt_need je,ylt_fail
    cmp newx,160
    ylt_need jbe,ylt_fail
    test newx,7
    ylt_need jz,ylt_fail
    cmp newy,200
    ylt_need jbe,ylt_fail
    test newy,3
    ylt_need jz,ylt_fail
ylt_apply:
    call ylt_latch
    mov ax,newx
    mov dx,newy
    call far ptr yp_move
    call yp_mode
    cmp ax,0b800h
    jne ylt_restore_no_draw
    mov ax,yp_left
    cmp ax,newx
    jne ylt_restore
    mov ax,yp_top
    cmp ax,newy
    jne ylt_restore
    mov ax,1
    jmp short ylt_done
ylt_restore:
    mov ax,oldw
    mov bx,oldh
    call ylt_latch
    mov ax,oldx
    mov dx,oldy
    call far ptr yp_move
    jmp short ylt_fail
ylt_restore_no_draw:
    mov ax,oldw
    mov bx,oldh
    call ylt_latch
    mov ax,oldx
    mov yp_left,ax
    mov ax,oldy
    mov yp_top,ax
ylt_fail:
    xor ax,ax
ylt_done:
cEnd

ylt_latch proc near
    pushf
    cli
    mov yp_w,ax
    mov yp_h,bx
    mov shadow_device.bmWidth,ax
    mov shadow_device.bmHeight,bx
    popf
    ret
ylt_latch endp
