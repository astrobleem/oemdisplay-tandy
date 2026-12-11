; Private owned-shell experiment only. A caller must prove current
; stock USER/GDI windows, DCs and cursor states before any geometry move.
; Kept out of the cold-profile driver; never changes physical mode/palette.
cProc Pc1Geometry,<FAR,PUBLIC,WIN,PASCAL>,<bx,cx,dx,si,di,es>
    parmW wantW
    parmW wantH
    parmW leftpx
    parmW toppx
cBegin
    xor ax,ax
    cmp enabled_flag,1
    jne P1ShapeOutEarly
    mov bx,40h
    mov es,bx
    cmp byte ptr es:[49h],4
    jne P1ShapeOutEarly
    mov bx,wantW
    mov cx,wantH
    cmp bx,160
    jne P1ShapeWide
    cmp cx,200
    jne P1ShapeOutEarly
    cmp leftpx,0
    jne P1ShapeOutEarly
    cmp toppx,0
    jne P1ShapeOutEarly
    jmp short P1ShapeCurrent
P1ShapeWide:
    cmp bx,320
    jne P1ShapeOutEarly
    cmp cx,240
    jne P1ShapeOutEarly
    cmp leftpx,160
    ja P1ShapeOutEarly
    cmp toppx,40
    ja P1ShapeOutEarly
    jmp short P1ShapeCurrent
P1ShapeOutEarly:
    jmp P1ShapeOut
P1ShapeCurrent:
    mov bx,live_active
    cmp bx,shadow_device.bmWidth
    jne P1ShapeOut
    mov bx,pc1_height
    cmp bx,shadow_device.bmHeight
    jne P1ShapeOut
    cmp shadow_device.bmWidthBytes,40
    jne P1ShapeOut
    cmp word ptr shadow_device.bmBits,offset shadow_bits
    jne P1ShapeOut
    mov bx,seg shadow_bits
    cmp word ptr shadow_device.bmBits+2,bx
    jne P1ShapeOut
    call cursor_hide
    mov ax,wantW
    mov live_width,ax
    mov live_active,ax
    mov shadow_device.bmWidth,ax
    mov ax,wantH
    mov pc1_height,ax
    mov shadow_device.bmHeight,ax
    mov bx,40
    mul bx
    mov word ptr shadow_device.bmWidthPlanes,ax
    mov ax,leftpx
    mov pc1_x,ax
    mov ax,toppx
    mov pc1_y,ax
    call FlushShadow
    call cursor_show
    mov ax,1
P1ShapeOut:
cEnd
