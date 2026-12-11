; Standalone V6355D B800 software presenter. Logical stride is always
; 160 bytes/row (4 planes x 40 bytes), not the native 80 packed bytes.
public FlushShadow,FlushRows,FlushRetainRows,FlushColumns,FlushRetainColumns
FlushShadow proc near
    push ax
    push bx
    xor ax,ax
    mov bx,yp_h
    call FlushRows
    pop bx
    pop ax
    ret
FlushShadow endp
FlushRetainRows label near
FlushRows proc near
    push cx
    push dx
    xor cx,cx
    mov dx,40
    call FlushColumns
    pop dx
    pop cx
    ret
FlushRows endp
FlushRetainColumns label near
FlushColumns proc near
    pushf
    push ax
    push bx
    push cx
    push dx
    push si
    push di
    push ds
    push es
    push bp
    mov bp,sp
    sub sp,14
    cmp enabled_flag,0
    jne yp_flush_mode
    jmp yp_flush_done
yp_flush_mode:
    push ax
    call far ptr yp_mode
    or ax,ax
    pop ax
    jnz yp_clip_top
    jmp yp_flush_done
yp_clip_top:
    cmp ax,yp_top
    jge yp_clip_bottom
    mov ax,yp_top
yp_clip_bottom:
    mov si,yp_top
    mov ss:[bp-10],si
    add si,200
    cmp si,yp_h
    jle yp_h_test
    mov si,yp_h
yp_h_test:
    cmp bx,si
    jle yp_clip_left
    mov bx,si
yp_clip_left:
    cmp ax,bx
    jl yp_has_y
    jmp yp_flush_done
yp_has_y:
    mov ss:[bp-2],ax
    mov ss:[bp-4],bx
    mov si,yp_left
    shr si,1
    shr si,1
    shr si,1
    mov ss:[bp-12],si
    cmp cx,si
    jge yp_clip_right
    mov cx,si
yp_clip_right:
    add si,20
    cmp dx,si
    jle yp_check_width
    mov dx,si
yp_check_width:
    cmp cx,dx
    jl yp_has_x
    jmp yp_flush_done
yp_has_x:
    mov ss:[bp-6],cx
    sub dx,cx
    mov ss:[bp-8],dx
    sub cx,ss:[bp-12]
    shl cx,1
    shl cx,1
    mov ss:[bp-14],cx
    call cursor_hide
    cld
    mov ax,seg shadow_bits
    mov ds,ax
    mov ax,0b800h
    mov es,ax
yp_emit_row:
    mov ax,ss:[bp-2]
    mov bx,160
    mul bx
    mov si,ax
    add si,offset shadow_bits
    add si,ss:[bp-6]
    mov ax,ss:[bp-2]
    sub ax,ss:[bp-10]
    mov di,ax
    and di,1
    mov cl,13
    shl di,cl
    shr ax,1
    mov bx,80
    mul bx
    add di,ax
    add di,ss:[bp-14]
    mov cx,ss:[bp-8]
yp_emit_group:
    mov ah,[si]
    mov bl,[si+40]
    mov bh,[si+80]
    mov dh,[si+120]
    rept 4
      get_nibble
      shl al,1
      shl al,1
      shl al,1
      shl al,1
      mov dl,al
      get_nibble
      or al,dl
      stosb
    endm
    inc si
    dec cx
    jz yp_emit_row_done
    jmp yp_emit_group
yp_emit_row_done:
    inc word ptr ss:[bp-2]
    mov ax,ss:[bp-2]
    cmp ax,ss:[bp-4]
    jge yp_end_rows
    jmp yp_emit_row
yp_end_rows:
    call cursor_show
yp_flush_done:
    mov sp,bp
    pop bp
    pop es
    pop ds
    pop di
    pop si
    pop dx
    pop cx
    pop bx
    pop ax
    popf
    ret
FlushColumns endp

yp_move proc far
    ; AX/DX are requested positions in absolute logical pixels.
    push bx
    push ds
    mov bx,seg yp_left
    mov ds,bx
    or ax,ax
    jns yp_left_nonnegative
    xor ax,ax
yp_left_nonnegative:
    cmp ax,160
    jle yp_left_valid
    mov ax,160
yp_left_valid:
    and ax,0fff8h
    or dx,dx
    jns yp_top_nonnegative
    xor dx,dx
yp_top_nonnegative:
    cmp dx,200
    jle yp_top_valid
    mov dx,200
yp_top_valid:
    and dx,0fffch
    cmp ax,yp_left
    jne yp_repaint
    cmp dx,yp_top
    je yp_move_exit
yp_repaint:
    call cursor_hide
    mov yp_left,ax
    mov yp_top,dx
    call FlushShadow
    call cursor_show
yp_move_exit:
    pop ds
    pop bx
    retf
yp_move endp
