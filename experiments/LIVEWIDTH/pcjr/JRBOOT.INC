; One split PCjr driver; selects logical boot geometry only. No RUN-time
; switch or change to the protected, native mode-09 physical aperture.
externFP GetProfileInt
jrboot_section db 'PCjr viewport',0
jrboot_key db 'Fixed',0

jr_boot_select proc near
    cmp jr_boot_latched,0
    jne jrboot_selected
    mov jr_boot_latched,1
    push cs
    mov ax,offset jrboot_section
    push ax
    push cs
    mov ax,offset jrboot_key
    push ax
    xor ax,ax
    push ax
    call GetProfileInt
    cmp ax,1
    jne jrboot_selected
    mov jr_boot_w,320
    mov jr_boot_h,200
jrboot_selected:
    ret
jr_boot_select endp

; The boot-test reader first proves the active private descriptor still
; references the same two permanent bands and the guarded native aperture.
jr_boot_surface proc near
    call jr_pan_ready
    cmp ax,1800h
    je jrboot_aperture_ok
    jmp jrboot_no
jrboot_aperture_ok:
    mov bx,jr_boot_w
    cmp shadow_device.bmWidth,bx
    jne jrboot_no
    cmp jr_boot_inq_w,bx
    jne jrboot_no
    cmp jr_boot_pdev_w,bx
    jne jrboot_no
    mov bx,jr_boot_h
    cmp shadow_device.bmHeight,bx
    jne jrboot_no
    cmp jr_boot_inq_h,bx
    jne jrboot_no
    cmp jr_boot_pdev_h,bx
    jne jrboot_no
    cmp shadow_device.bmWidthBytes,80
    jne jrboot_no
    cmp shadow_device.bmScanSegment,200
    jne jrboot_no
    cmp shadow_device.bmFillBytes,1536
    jne jrboot_no
    cmp word ptr shadow_device.bmWidthPlanes,32000
    jne jrboot_no
    cmp word ptr shadow_device.bmWidthPlanes+2,0
    jne jrboot_no
    cmp shadow_device.bmPlanes,4
    jne jrboot_no
    cmp shadow_device.bmBitsPixel,1
    jne jrboot_no
    mov ax,seg shadow_bits
    cmp word ptr shadow_device.bmBits+2,ax
    jne jrboot_no
    cmp word ptr shadow_device.bmBits,offset shadow_bits
    jne jrboot_no
    mov bx,seg shadow_tail
    sub bx,ax
    jz jrboot_no
    cmp shadow_device.bmSegmentIndex,bx
    jne jrboot_no
    mov ax,1
    ret
jrboot_no:
    xor ax,ax
    ret
jr_boot_surface endp

cProc JrBootRow,<FAR,PUBLIC,WIN,PASCAL>,<bx,dx,si,es>
    parmW row
cBegin
    mov ax,row
    cmp ax,0ffffh
    jne jrboot_row_check
    mov ax,4a42h
    jmp short jrboot_row_done
jrboot_row_check:
    cmp ax,400
    jae jrboot_row_bad
    call jr_boot_surface
    or ax,ax
    jz jrboot_row_bad
    mov ax,row
    call jr_boot_row
    jmp short jrboot_row_done
jrboot_row_bad:
    xor ax,ax
jrboot_row_done:
cEnd

cProc JrBootInk,<FAR,PUBLIC,WIN,PASCAL>,<bx,cx,dx,si,di,es>
    parmW column
    parmW row
cBegin
    cmp column,640
    jae jrboot_ink_bad
    cmp row,400
    jae jrboot_ink_bad
    call jr_boot_surface
    or ax,ax
    jz jrboot_ink_bad
    mov cx,column
    mov ax,row
    call jr_boot_ink
    jmp short jrboot_ink_done
jrboot_ink_bad:
    mov ax,0ffffh
jrboot_ink_done:
cEnd
