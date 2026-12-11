; Driver-only clipped physical projection (mode ownership checked at Enable).
; AX/BX signed logical top/bottom, CX/DX signed logical left/right, exclusive.
; Preserve caller regs. Copy complete aligned physical 8-pixel groups from
; backing so an adjacent nibble survives; clamp both axes before mapping.
public FlushShadow,FlushRows
FlushShadow proc near
    push ax
    push bx
    xor ax,ax
    mov bx,240
    call FlushRows
    pop bx
    pop ax
    ret
FlushRows label near
    push cx
    push dx
    xor cx,cx
    mov dx,320
    call FlushSpan
    pop dx
    pop cx
    ret
FlushShadow endp

FlushSpan proc near
    cmp enabled_flag,0
    jne P1WActive
    ret
P1WActive:
    pushf
    push bp
    mov bp,sp
    sub sp,14   ; py, pend, group, groups, row, shift, remaining
    push ax
    push bx
    push cx
    push dx
    push si
    push di
    push ds
    push es
    ; Clamp in logical coordinates first.
    mov si,pc1_y
    cmp ax,si
    jge P1WTop
    mov ax,si
P1WTop:
    mov di,si
    add di,200
    cmp bx,di
    jle P1WBottom
    mov bx,di
P1WBottom:
    cmp ax,bx
    jl P1WNonEmptyY
    jmp P1WRestore
P1WNonEmptyY:
    sub ax,si
    sub bx,si
    mov [bp-2],ax
    mov [bp-4],bx
    mov si,pc1_x
    cmp cx,si
    jge P1WLeft
    mov cx,si
P1WLeft:
    mov di,si
    add di,160
    cmp dx,di
    jle P1WRight
    mov dx,di
P1WRight:
    cmp cx,dx
    jl P1WNonEmpty
    jmp P1WRestore
P1WNonEmpty:
    sub cx,si
    sub dx,si
    add dx,7
    mov di,cx
    mov cl,3
    shr di,cl
    shr dx,cl
    sub dx,di
    mov [bp-6],di
    mov [bp-8],dx
    ; Source line is logical; destination bank is physical.
    mov ax,[bp-2]
    add ax,pc1_y
    mov cx,160
    mul cx
    mov dx,pc1_x
    mov bx,dx
    and bx,7
    mov [bp-12],bx
    mov cl,3
    shr dx,cl
    add ax,dx
    add ax,di
    mov [bp-10],ax
    call cursor_hide
    cld
    mov ax,seg shadow_bits
    mov ds,ax
    mov ax,0b000h
    mov es,ax
P1WRow:
    mov ax,[bp-2]
    shr ax,1
    mov bx,0
    jnc P1WEven
    mov bx,2000h
P1WEven:
    mov cx,80
    mul cx
    add ax,bx
    mov di,[bp-6]
    shl di,1
    shl di,1
    add di,ax
    mov si,[bp-10]
    mov ax,[bp-8]
    mov [bp-14],ax
    mov cl,byte ptr [bp-12]
P1WGroup:
    ; GDI shadow plane order differs from physical PC1 RGBI. Keep
    ; the accepted PC1 GDI P3,P0,P1,P2 to wire-nibble bit order.
    P1Load dl,80
    P1Load dh,40
    P1Load bl,0
    P1Load bh,120
    rept 4
        xor al,al
        P1Pixel
        P1Pixel
        stosb
    endm
    inc si
    dec word ptr [bp-14]
    jz P1WNext
    jmp P1WGroup
P1WNext:
    add word ptr [bp-10],160
    inc word ptr [bp-2]
    mov ax,[bp-2]
    cmp ax,[bp-4]
    jge P1WPainted
    jmp P1WRow
P1WPainted:
    call cursor_show
P1WRestore:
    pop es
    pop ds
    pop di
    pop si
    pop dx
    pop cx
    pop bx
    pop ax
    mov sp,bp
    pop bp
    popf
    ret
FlushSpan endp

; Private test access. No Windows geometry, window metrics or HDC edits.
cProc Pc1View,<FAR,PUBLIC,WIN,PASCAL>,<si,di>
    parmW xpos
    parmW ypos
cBegin
    xor ax,ax
    cmp enabled_flag,1
    jne P1ViewOut
    mov bx,40h
    mov es,bx
    cmp byte ptr es:[49h],4
    jne P1ViewOut
    mov bx,live_active
    sub bx,160
    cmp xpos,bx
    ja P1ViewOut
    mov bx,pc1_height
    sub bx,200
    cmp ypos,bx
    ja P1ViewOut
    call cursor_hide
    mov ax,xpos
    mov pc1_x,ax
    mov ax,ypos
    mov pc1_y,ax
    call FlushShadow
    call cursor_show
    mov ax,1
P1ViewOut:
cEnd
