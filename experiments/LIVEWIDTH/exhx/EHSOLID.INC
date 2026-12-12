; Detached solid copy, only on a separately owned initialized ES:0 64000
; byte scratch band. Caller must prove segment ownership before calling.
; AX=row, BX=left, CX=exclusive right, DX=ink (0..15). Preserve all regs.
; CF=1 refuses before writes. Only bytes for 0..319 x, 0..199 y may change.
eh_fixed_solid proc near
    push bp
    mov bp,sp
    sub sp,12
    push ax
    push bx
    push cx
    push dx
    push si
    push di
    cmp ax,200
    jae eh_solid_bad
    cmp bx,cx
    jae eh_solid_bad
    cmp cx,320
    ja eh_solid_bad
    cmp dx,15
    ja eh_solid_bad
    mov si,es
    or si,si
    jz eh_solid_bad
    jmp short eh_solid_draw
eh_solid_bad:
    stc
    jmp eh_solid_done
eh_solid_draw:
    mov [bp-2],dx           ; ink
    dec cx
    mov [bp-4],cx           ; inclusive right
    mov si,320
    mul si
    mov di,ax
    mov si,ax
    mov ax,bx
    and ax,7
    mov cl,al
    mov al,0ffh
    shr al,cl
    mov [bp-6],al           ; left mask
    mov ax,[bp-4]
    and ax,7
    mov cl,7
    sub cl,al
    mov al,0ffh
    shl al,cl
    mov [bp-8],al           ; right mask
    mov ax,[bp-4]
    shr ax,1
    shr ax,1
    shr ax,1
    add si,ax
    mov [bp-10],si          ; last group
    shr bx,1
    shr bx,1
    shr bx,1
    add di,bx
    mov [bp-12],di          ; first group
    mov bx,[bp-2]
eh_solid_next:
    mov dl,0ffh
    cmp di,[bp-12]
    jne eh_solid_notleft
    and dl,[bp-6]
eh_solid_notleft:
    cmp di,[bp-10]
    jne eh_solid_notright
    and dl,[bp-8]
eh_solid_notright:
    mov dh,dl
    not dh
    mov al,es:[di]
    and al,dh
    test bl,1
    jz eh_solid_plane0
    or al,dl
eh_solid_plane0:
    mov es:[di],al
    mov al,es:[di+80]
    and al,dh
    test bl,2
    jz eh_solid_plane1
    or al,dl
eh_solid_plane1:
    mov es:[di+80],al
    mov al,es:[di+160]
    and al,dh
    test bl,4
    jz eh_solid_plane2
    or al,dl
eh_solid_plane2:
    mov es:[di+160],al
    mov al,es:[di+240]
    and al,dh
    test bl,8
    jz eh_solid_plane3
    or al,dl
eh_solid_plane3:
    mov es:[di+240],al
    inc di
    cmp di,[bp-10]
    jbe eh_solid_next
    clc
eh_solid_done:
    pop di
    pop si
    pop dx
    pop cx
    pop bx
    pop ax
    mov sp,bp
    pop bp
    ret
eh_fixed_solid endp
