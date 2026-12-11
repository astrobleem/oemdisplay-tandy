; Lab-only. Both desktops retain the same scan-interleaved 32,000 bytes
; and 40-byte plane pitch. No CRTC, page, width or address changes.
externFP GetProfileInt
externFP GetWinFlags
cg_section db 'CGA text viewport',0
cg_key db 'Fixed',0

; AX=160 or 320. No external calls between changing these words and
; completing/restoring an in-driver trial. No borrowed GDI descriptor.
cg_shape proc near
    mov cg_width,ax
    mov shadow_device.bmWidth,ax
    cmp ax,VIEW_COLS
    je cg_small
    mov cg_height,SCREEN_HEIGHT
    mov shadow_device.bmHeight,SCREEN_HEIGHT
    mov word ptr shadow_device.bmWidthPlanes,SCREEN_W_BYTES*SCREEN_HEIGHT
    ret
cg_small:
    mov cg_height,VIEW_ROWS
    mov shadow_device.bmHeight,VIEW_ROWS
    mov word ptr shadow_device.bmWidthPlanes,SCREEN_W_BYTES*VIEW_ROWS
    ret
cg_shape endp

cg_choose proc near
    cmp cg_picked,0
    jne cg_selected
    mov cg_picked,1
    push cs
    mov ax,offset cg_section
    push ax
    push cs
    mov ax,offset cg_key
    push ax
    xor ax,ax
    push ax
    call GetProfileInt
    cmp ax,1
    jne cg_selected
    mov ax,VIEW_COLS
    call cg_shape
cg_selected:
    ret
cg_choose endp

cg_need macro cond,failed
    local ok
    cond ok
    jmp failed
ok:
endm

; Check real-mode ranges, descriptor pitch, visible bounds, and the exact
; private raster's BIOS bookkeeping. BDA is not a hardware CRTC readback.
cg_check proc near
    cmp cg_picked,1
    cg_need je,cg_bad
    cmp enabled_flag,1
    cg_need je,cg_bad
    cmp cga_vram_depth,0
    cg_need je,cg_bad
    cmp shadow_device.bmType,0
    cg_need je,cg_bad
    cmp shadow_device.bmWidthBytes,SCREEN_W_BYTES
    cg_need je,cg_bad
    cmp word ptr shadow_device.bmPlanes,0104h
    cg_need je,cg_bad
    cmp word ptr shadow_device.bmBits,0
    cg_need je,cg_bad
    mov ax,seg shadow_bits
    cmp word ptr shadow_device.bmBits+2,ax
    cg_need je,cg_bad
    cmp ax,50h
    cg_need jae,cg_bad
    cmp ax,0a000h-2000
    cg_need jbe,cg_bad
    cmp word ptr shadow_device.bmWidthPlanes+2,0
    cg_need je,cg_bad
    cmp shadow_device.bmSegmentIndex,0
    cg_need je,cg_bad
    cmp shadow_device.bmScanSegment,0
    cg_need je,cg_bad
    cmp shadow_device.bmFillBytes,0
    cg_need je,cg_bad
    mov ax,cg_width
    cmp ax,shadow_device.bmWidth
    cg_need je,cg_bad
    mov bx,cg_height
    cmp bx,shadow_device.bmHeight
    cg_need je,cg_bad
    cmp ax,VIEW_COLS
    jne cg_check_full
    cmp bx,VIEW_ROWS
    cg_need je,cg_bad
    cmp word ptr shadow_device.bmWidthPlanes,4000
    cg_need je,cg_bad
    jmp short cg_bounds
cg_check_full:
    cmp ax,SCREEN_WIDTH
    cg_need je,cg_bad
    cmp bx,SCREEN_HEIGHT
    cg_need je,cg_bad
    cmp word ptr shadow_device.bmWidthPlanes,8000
    cg_need je,cg_bad
cg_bounds:
    sub ax,VIEW_COLS
    cmp pan_x,ax
    ja cg_bad
    sub bx,VIEW_ROWS
    cmp pan_top,bx
    ja cg_bad
    mov ax,pan_x
    test ax,7
    jnz cg_bad
    mov cl,3
    shr ax,cl
    cmp ax,pan_xb
    jne cg_bad
    add ax,VIEW_BYTES
    cmp ax,pan_xr
    jne cg_bad
    mov ax,pan_top
    add ax,VIEW_ROWS
    cmp ax,pan_bottom
    jne cg_bad
    mov ax,40h
    mov es,ax
    cmp byte ptr es:[49h],3
    jne cg_bad
    cmp byte ptr es:[62h],0
    jne cg_bad
    cmp word ptr es:[4eh],0
    jne cg_bad
    cmp word ptr es:[63h],3d4h
    jne cg_bad
    cmp byte ptr es:[65h],9
    jne cg_bad
    clc
    ret
cg_bad:
    stc
    ret
cg_check endp

; Private diagnostics only. operation=0: identity; 1: current width;
; 2: trial the other shape, return its first CGA word; 3: abort between
; staging dimensions and moving, return 1 only after restoring the original.
; Unknown or unexpected state returns 0. Never expose a half-staged shape
; to USER/GDI, and never leave a change installed on return.
cProc CgViewProbe,<FAR,PUBLIC,WIN,PASCAL>,<bx,cx,dx,si,di,es>
    parmW operation
    localW savedW
    localW savedX
    localW savedY
    localW answer
cBegin
    mov answer,0
    mov ax,operation
    or ax,ax
    jnz cg_op
    mov answer,4347h
    jmp cg_done
cg_op:
    cmp ax,3
    cg_need jbe,cg_done
    call GetWinFlags
    test ax,1
    cg_need jz,cg_done
    call cg_check
    cg_need jnc,cg_done
    mov ax,cg_width
    cmp operation,1
    jne cg_trial
    mov answer,ax
    jmp cg_done
cg_trial:
    mov savedW,ax
    mov bx,pan_x
    mov savedX,bx
    mov bx,pan_top
    mov savedY,bx
    mov bx,VIEW_COLS+SCREEN_WIDTH
    sub bx,ax
    mov ax,bx
    call cg_shape
    cmp operation,3
    jne cg_present
    mov answer,1
    jmp short cg_restore
cg_present:
    ; Fixed clamps to home; full can show the opposite corner.
    mov ax,SCREEN_WIDTH-VIEW_COLS
    mov dx,SCREEN_HEIGHT-VIEW_ROWS
    call pan_set
    call cg_check
    jc cg_restore
    mov ax,cg_width
    sub ax,VIEW_COLS
    cmp ax,pan_x
    jne cg_restore
    mov ax,cg_height
    sub ax,VIEW_ROWS
    cmp ax,pan_top
    jne cg_restore
    call cga_vram_begin
    mov ax,0b800h
    mov es,ax
    mov ax,es:[0]
    mov answer,ax
    call cga_vram_end
cg_restore:
    mov ax,savedW
    call cg_shape
    mov ax,savedX
    mov dx,savedY
    call pan_set
    call cg_check
    jc cg_lost
    mov ax,savedX
    cmp ax,pan_x
    jne cg_lost
    mov ax,savedY
    cmp ax,pan_top
    jne cg_lost
    mov ax,savedW
    cmp ax,cg_width
    je cg_done
cg_lost:
    mov answer,0
cg_done:
    mov ax,answer
cEnd
