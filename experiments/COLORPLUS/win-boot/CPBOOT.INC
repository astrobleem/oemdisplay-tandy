; Latched while Windows initializes the display driver's inquiry profile.
; Unknown values and missing key retain the established full CPPAN boot.
externFP GetProfileInt
cpboot_section db 'ColorPlus viewport',0
cpboot_key db 'Fixed',0
cp_boot_select proc near
    cmp cp_boot_latched,0
    jne cp_boot_picked
    mov cp_boot_latched,1
    push cs
    mov ax,offset cpboot_section
    push ax
    push cs
    mov ax,offset cpboot_key
    push ax
    xor ax,ax
    push ax
    call GetProfileInt
    cmp ax,1
    jne cp_boot_picked
    mov cp_boot_w,320
    mov cp_boot_h,200
cp_boot_picked:
    ret
cp_boot_select endp

cProc CpBackingRow,<FAR,PUBLIC,WIN,PASCAL>,<bx,dx,si,es>
    parmW row
cBegin
    mov ax,row
    cmp ax,0ffffh
    jne cp_scan_op
    mov ax,4355h
    jmp short cp_scan_done
cp_scan_op:
    cmp ax,400
    jae cp_bad_row
    mov ax,1
    push ax
    call CpViewportGate
    cmp ax,7
    jne cp_bad_row
    mov ax,row
    call cp_probe_row
    jmp short cp_scan_done
cp_bad_row:
    xor ax,ax
cp_scan_done:
cEnd
