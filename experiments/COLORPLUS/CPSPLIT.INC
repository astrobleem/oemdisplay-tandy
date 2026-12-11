; Opt-in ColorPlus preflight for a known CP backend, not adapter detection.
; Read-back at all four bank tails after presenting an ordinary CGA mode.
; Compare only unseen padding (80 bytes * 100 scanlines = 1F40h per bank).
; No hardware programming; no stack/DOS calls while temporary bytes exist.
; DS is not used. Preserves every register except AX, and preserves FLAGS.
; AX=000Fh: four independent low/high pairs restored. AX=0000h: bad
; context/no pairs independent. Partial bits are not a pass. Bit 15 means
; at least one original readback did not restore. Refuse user-mode change
; unless the exact 000Fh is returned. Port 03DDh is write-only: this does
; not prove scanout depth, intended mode, or unique hardware identity.
CPCheckSplit proc near
    pushf
    push bx
    push cx
    push dx
    push si
    push di
    push es
    xor ax,ax
    mov bx,40h
    mov es,bx
    cmp word ptr es:[63h],3d4h  ; color CRTC
    jne cps_exit
    cmp byte ptr es:[62h],0    ; visible BIOS page zero
    jne cps_exit
    cmp word ptr es:[4eh],0    ; no BIOS page offset
    jne cps_exit
    ; Only the normal ColorPlus-backed CGA timing families.
    mov bl,es:[49h]
    cmp bl,4
    je cps_start
    cmp bl,6
    jne cps_exit
cps_start:
    mov bx,0b800h
    mov es,bx
    mov bx,1
    xor di,di
    mov cx,4
cps_pair:
    mov si,cs:cps_offsets[di]
    pushf
    cli
    mov dl,es:[si]
    mov dh,es:[si+4000h]
    mov byte ptr es:[si],5ah
    mov byte ptr es:[si+4000h],0a5h
    cmp byte ptr es:[si],5ah
    jne cps_restore
    cmp byte ptr es:[si+4000h],0a5h
    jne cps_restore
    or ax,bx
cps_restore:
    ; Alias reads must have had the same old value. Either order still
    ; restores them. Restore the upper byte, then the primary byte.
    mov es:[si+4000h],dh
    mov es:[si],dl
    cmp es:[si],dl
    jne cps_lost
    cmp es:[si+4000h],dh
    je cps_continue
cps_lost:
    or ax,8000h
cps_continue:
    popf
    inc di
    inc di
    shl bx,1
    loop cps_pair
cps_exit:
    pop es
    pop di
    pop si
    pop dx
    pop cx
    pop bx
    popf
    ret
CPCheckSplit endp
cps_offsets dw 1f40h,1fffh,3f40h,3fffh
