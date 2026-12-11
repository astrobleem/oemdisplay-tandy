; V6355D hardware transaction. BIOS initializes CGA timing first. No writes to
; Yamaha timing/centering registers 64h..67h: preserve monitor calibration.
; All ports require DX: an immediate OUT would truncate 03DDh to DDh.
; RGB333 applies to analog RGB/SCART. Digital RGBI remains fixed 16 colors.
yam_palette db 000h,000h,000h,005h,000h,050h,000h,055h,005h,000h,005h,005h,005h,020h,005h,055h,002h,022h,002h,027h,002h,072h,002h,077h,007h,022h,007h,027h,007h,072h,007h,077h
YamEnter proc near
    pushf
    push ax
    push bx
    push cx
    push dx
    push si
    push di
    push bp
    push ds
    push es
    mov ax,0004h
    int 10h
    cli
    mov dx,03d8h
    mov al,04ah
    out dx,al
    mov dx,03d9h
    xor al,al
    out dx,al
    mov dx,03ddh
    mov al,040h
    out dx,al
    mov dx,03deh
    mov si,offset yam_palette
    mov cx,32
YamPaletteLoop:
    mov al,cs:[si]
    out dx,al
    inc si
    loop YamPaletteLoop
    mov dx,03ddh
    mov al,080h
    out dx,al
    pop es
    pop ds
    pop bp
    pop di
    pop si
    pop dx
    pop cx
    pop bx
    pop ax
    popf
    ret
YamEnter endp

; Close any extended transaction, then BIOS restores the saved ordinary mode.
; Preserve FLAGS, including a caller which entered with interrupts disabled.
YamLeave proc near
    pushf
    push ax
    push dx
    cli
    mov dx,03ddh
    mov al,080h
    out dx,al
    pop dx
    pop ax
    popf
    ret
YamLeave endp
