; Video II guarded native viewport. The underlying screen stays 640x200x16.
; Never stage this with a banked EX/HX driver or a 640x4/2 projection only.
t2vp_low_live proc near
    mov ah,0fh
    int 10h
    or bh,bh
    jnz t2vpl_bad
    cmp al,9
    jne t2vpl_bad
    mov ax,40h
    mov es,ax
    cmp byte ptr es:[49h],9
    jne t2vpl_bad
    cmp byte ptr es:[62h],0
    jne t2vpl_bad
    clc
    ret
t2vpl_bad:
    stc
    ret
t2vp_low_live endp

; DI=FFFF full (0Ah with Video II linear timing), 0..40 origin in 8-px
; groups. Only program physical mode when changing aperture, not scrolling.
t2vp_program proc near
    cmp di,0ffffh
    jne t2vpp_low
    mov si,16
    call t2w_program
    ret
t2vpp_low:
    mov dx,03dah               ; leave the linear Video II extension first
    mov al,5
    out dx,al
    mov dx,03deh
    xor al,al
    out dx,al
    mov ax,9
    int 10h
    call t2vp_low_live
    jc t2vpp_ret
    xor bx,bx
t2vpp_pal:
    mov bh,bl
    mov ax,1000h
    int 10h
    inc bl
    cmp bl,16
    jb t2vpp_pal
    mov t2_page,0b800h
    mov t2_row_bytes,160
    call t2vp_low_live
t2vpp_ret:
    ret
t2vp_program endp

; 0 capability, 1 active, 2 origin or FFFF, 3 physical width.
; Refuse a stale page, a color projection, or a disabled/busy driver.
cProc T2PanControl,<FAR,PUBLIC,WIN,PASCAL>,<bx,si,di,es>
    parmW operation
cBegin
    cmp enabled_flag,1
    t2_check_guard je,t2vp_failure
    cmp t2_tx,0
    t2_check_guard je,t2vp_failure
    cmp t2_active,640
    t2_check_guard je,t2vp_failure
    cmp t2_proj,0
    t2_check_guard je,t2vp_failure
    call t2_guard
    or ax,ax
    t2_check_guard jnz,t2vp_failure
    cmp t2_pan,0ffffh
    jne t2vp_crop
    cmp t2_page,0a000h
    t2_check_guard je,t2vp_failure
    cmp t2_row_bytes,320
    t2_check_guard je,t2vp_failure
    mov si,16
    call t2w_live
    t2_check_guard jnc,t2vp_failure
    mov bx,640
    jmp short t2vp_query
t2vp_crop:
    cmp t2_pan,40
    t2_check_guard jbe,t2vp_failure
    cmp t2_page,0b800h
    t2_check_guard je,t2vp_failure
    cmp t2_row_bytes,160
    t2_check_guard je,t2vp_failure
    call t2vp_low_live
    t2_check_guard jnc,t2vp_failure
    mov bx,320
t2vp_query:
    mov ax,operation
    or ax,ax
    jnz t2vp_not_sig
    mov ax,5650h
    jmp t2vp_done
t2vp_not_sig:
    cmp ax,3
    jne t2vp_not_width
    mov ax,bx
    jmp t2vp_done
t2vp_not_width:
    cmp ax,2
    jne t2vp_not_origin
    mov ax,t2_pan
    cmp ax,0ffffh
    t2_check_guard jne,t2vp_done
    shl ax,1
    shl ax,1
    shl ax,1
    jmp t2vp_done
t2vp_not_origin:
    cmp ax,1
    jne t2vp_change
    cmp t2_pan,0ffffh
    t2_check_guard je,t2vp_done
    jmp t2vp_failure
t2vp_change:
    mov di,0ffffh
    cmp ax,1100
    je t2vp_begin
    sub ax,1000
    cmp ax,40
    t2_check_guard jbe,t2vp_failure
    mov di,ax
t2vp_begin:
    cmp di,t2_pan
    t2_check_guard jne,t2vp_ok
    mov t2_tx,1
    call cursor_hide
    cmp t2_pan,0ffffh
    je t2vp_switch
    cmp di,0ffffh
    jne t2vp_publish
t2vp_switch:
    push di
    call t2vp_program
    pop di
    jnc t2vp_publish
    ; A failed target readback must not publish a new viewport. Program
    ; and repaint the previous scanout from the same canonical shadow.
    mov di,t2_pan
    call t2vp_program
    jc t2vp_lost
    call t2_repaint_all
    jmp short t2vp_refuse
t2vp_lost:
    mov enabled_flag,0
    call cursor_invalidate
t2vp_refuse:
    call cursor_show
    mov t2_tx,0
    jmp short t2vp_failure
t2vp_publish:
    mov t2_pan,di
    call t2_repaint_all
    call cursor_show
    mov t2_tx,0
t2vp_ok:
    mov ax,1
    jmp short t2vp_done
t2vp_failure:
    xor ax,ax
t2vp_done:
cEnd
