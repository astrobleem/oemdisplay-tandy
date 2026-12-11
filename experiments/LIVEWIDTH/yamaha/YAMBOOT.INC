externFP GetWinFlags
externFP GetProfileInt
yp_section db 'Yamaha B800 viewport',0
yp_arm db 'EmulatorFixture',0
yp_fixed db 'Fixed',0
yp_txarm db 'OwnedTransaction',0

yp_select proc near
    cmp yp_latched,0
    jne yp_profile_done
    mov yp_latched,1
    push cs
    mov ax,offset yp_section
    push ax
    push cs
    mov ax,offset yp_arm
    push ax
    xor ax,ax
    push ax
    call GetProfileInt
    cmp ax,1
    jne yp_profile_done
    mov yp_armed,1
    push cs
    mov ax,offset yp_section
    push ax
    push cs
    mov ax,offset yp_txarm
    push ax
    xor ax,ax
    push ax
    call GetProfileInt
    cmp ax,1
    jne yp_no_tx
    mov yp_live,1
yp_no_tx:
    push cs
    mov ax,offset yp_section
    push ax
    push cs
    mov ax,offset yp_fixed
    push ax
    xor ax,ax
    push ax
    call GetProfileInt
    cmp ax,1
    jne yp_profile_done
    mov yp_w,160
    mov yp_h,200
yp_profile_done:
    ret
yp_select endp

; There is no standalone-vendor ID in the V6355D read path. The emulator
; fixture pins that card. This gate does not pretend to auto-detect it.
yp_mode proc far
    push es
    xor ax,ax
    cmp yp_armed,1
    jne yp_mode_done
    mov ax,40h
    mov es,ax
    xor ax,ax
    cmp word ptr es:[63h],03d4h
    jne yp_mode_done
    cmp byte ptr es:[49h],4
    jne yp_mode_done
    mov ax,0b800h
yp_mode_done:
    pop es
    retf
yp_mode endp

cProc YamViewportReady,<FAR,PUBLIC,WIN,PASCAL>
cBegin
    xor ax,ax
    cmp enabled_flag,0
    je yp_public_done
    call yp_mode
yp_public_done:
cEnd
