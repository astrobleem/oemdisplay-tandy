; Controlled-private actuator. Not a public panel ABI. Initial 640×200
; comes from the unchanged native driver; only owned Win3 fixture may call.
CgaMonoActive proc near
    push bx
    push es
    mov bx,mono_width
    cmp bx,640
    je cma_high
    cmp bx,320
    je cma_low
    xor ax,ax
    jmp short cma_done
cma_high:
    mov ax,6
    mov bx,80
    jmp short cma_probe
cma_low:
    mov ax,4
    mov bx,40
cma_probe:
    push dx
    mov dx,40h
    mov es,dx
    cmp byte ptr es:[49h],al
    jne cma_no
    cmp word ptr es:[4ah],bx
    jne cma_no
    cmp word ptr es:[4eh],0
    jne cma_no
    mov ax,mono_width
    jmp short cma_pop
cma_no:
    xor ax,ax
cma_pop:
    pop dx
cma_done:
    pop es
    pop bx
    ret
CgaMonoActive endp

; Requested width in AX. Reuse the exact BIOS/palette sequences from the
; independently staged fixed CGA320 and CGA640 adapters.
CgaMonoProgram proc near
    push ds
    push es
    cmp ax,640
    je cmp_high
    mov ax,0004h
    int 10h
    mov ax,0b00h
    mov bx,0010h
    int 10h
    mov ax,0b00h
    mov bx,0101h
    int 10h
    jmp short cmp_done
cmp_high:
    mov ax,0006h
    int 10h
    mov ax,0b00h
    mov bx,000fh
    int 10h
cmp_done:
    pop es
    pop ds
    ret
CgaMonoProgram endp

cProc CgMonoWidth,<FAR,PUBLIC,WIN,PASCAL>,<bx,cx,dx,si,di,es>
    parmW requested
    localW prior
cBegin
    xor ax,ax
    cmp requested,0
    jne cmw_active
    mov ax,4d43h             ; "CM": distinct from CGAPAN or SL/2
    jmp short cmw_done
cmw_active:
    cmp enabled_flag,0
    je cmw_done
    call CgaMonoActive
    or ax,ax
    jz cmw_done
    cmp requested,1
    je cmw_done
    cmp requested,ax
    je cmw_done
    cmp requested,320
    je cmw_change
    cmp requested,640
    jne cmw_refuse
cmw_change:
    mov prior,ax
    call cursor_hide
    mov ax,requested
    call CgaMonoProgram
    mov ax,requested
    mov mono_width,ax
    call CgaMonoActive
    cmp ax,requested
    jne cmw_rollback
    mov shadow_device.bmWidth,ax
    call FlushShadow         ; cursor remains nested-hidden through upload
    call cursor_show
    mov ax,requested
    jmp short cmw_done
cmw_rollback:
    mov ax,prior
    call CgaMonoProgram
    mov ax,prior
    mov mono_width,ax
    call CgaMonoActive
    or ax,ax
    jz cmw_lost
    mov shadow_device.bmWidth,ax
    call FlushShadow
    call cursor_show
    jmp short cmw_refuse
cmw_lost:
    ; Can't authenticate the restored mode. Leave cursor and new writes off.
    mov enabled_flag,0
    call cursor_invalidate
cmw_refuse:
    xor ax,ax
cmw_done:
cEnd
