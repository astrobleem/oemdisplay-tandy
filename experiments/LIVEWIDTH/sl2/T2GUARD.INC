t2_check_guard macro skip,target
    local ok
    skip ok
    jmp target
ok:
endm
; Restricted test target. Verify the *current* DOS MCB/owner signature and
; SL/2 machine before any hardware change, including on re-enable.
externFP GetWinFlags
t2_guard proc near
    push bx
    push cx
    push dx
    push es
    call GetWinFlags
    test ax,1
    t2_check_guard jz,t2_guard_bad
    mov ax,40h
    mov es,ax
    cmp word ptr es:[13h],624
    t2_check_guard je,t2_guard_bad
    mov ah,0c0h
    int 15h
    t2_check_guard jnc,t2_guard_bad
    cmp byte ptr es:[bx+2],0ffh
    t2_check_guard je,t2_guard_bad
    cmp word ptr es:[bx+3],1300h
    t2_check_guard je,t2_guard_bad
    mov ah,52h
    int 21h
    cmp bx,2
    t2_check_guard jae,t2_guard_bad
    mov ax,es:[bx-2]
    mov cx,4096
t2_guard_step:
    cmp ax,50h
    t2_check_guard jae,t2_guard_bad
    cmp ax,8fffh
    t2_check_guard jbe,t2_guard_bad
    mov es,ax
    je t2_guard_top
    cmp byte ptr es:[0],'M'
    t2_check_guard je,t2_guard_bad
    add ax,es:[3]
    t2_check_guard jnc,t2_guard_bad
    inc ax
    loop t2_guard_step
    jmp t2_guard_bad
t2_guard_top:
    cmp byte ptr es:[0],'Z'
    t2_check_guard je,t2_guard_bad
    cmp word ptr es:[3],0c00h
    t2_check_guard je,t2_guard_bad
    mov ax,es:[1]
    cmp ax,50h
    t2_check_guard jae,t2_guard_bad
    cmp ax,8fffh
    t2_check_guard jb,t2_guard_bad
    mov es,ax
    cmp word ptr es:[0],20cdh
    t2_check_guard je,t2_guard_bad
    cmp word ptr es:[103h],04e54h       ; T N
    t2_check_guard je,t2_guard_bad
    cmp word ptr es:[105h],05944h       ; D Y
    t2_check_guard je,t2_guard_bad
    cmp word ptr es:[107h],03256h       ; V 2
    t2_check_guard je,t2_guard_bad
    cmp word ptr es:[109h],03152h       ; R 1
    t2_check_guard je,t2_guard_bad
    cmp word ptr es:[10bh],9000h
    t2_check_guard je,t2_guard_bad
    cmp word ptr es:[10dh],0c00h
    t2_check_guard je,t2_guard_bad
    mov ax,1
    jmp short t2_guard_done
t2_guard_bad:
    xor ax,ax
t2_guard_done:
    pop es
    pop dx
    pop cx
    pop bx
    ret
t2_guard endp
