; Developer-only preflight. No USER/GDI writes, mode writes or pan toggles.
; Preserve exact split backing and reject any altered descriptor.
; operation=0 returns exact replacement-driver identity/version.
; operation=1 returns bit 0 for two valid bands, bit 1 for stable
; programmed mode-04 context, bit 2 for distinct/restored hidden tails.
; Only 0007h is acceptable for an eventual separate transaction.
; Operation=2 is reserved and refuses; others are unsupported.
externFP GetWinFlags
cp_need macro condition,failed
    local ok
    condition ok
    jmp failed
ok:
endm

; AX=start seg, BX=tail seg; both bands hold 4000 paragraphs.
; Reject low memory, upper video, arithmetic wrap and any overlap.
cp_validate_bands proc near
    cmp ax,50h
    jb cp_band_bad
    cmp bx,50h
    jb cp_band_bad
    mov dx,ax
    mov cx,bx
    add dx,4000
    jc cp_band_bad
    add cx,4000
    jc cp_band_bad
    cmp dx,0a000h
    ja cp_band_bad
    cmp cx,0a000h
    ja cp_band_bad
    cmp dx,bx
    jbe cp_band_good
    cmp cx,ax
    ja cp_band_bad
cp_band_good:
    clc
    ret
cp_band_bad:
    stc
    ret
cp_validate_bands endp

cProc CpViewportGate,<FAR,PUBLIC,WIN,PASCAL>,<bx,cx,dx,si,di,es>
    parmW operation
cBegin
    mov ax,operation
    or ax,ax
    jnz cp_gate_check
    mov ax,4351h
    jmp cp_gate_exit
cp_gate_check:
    xor si,si
    cmp ax,1
    cp_need je,cp_gate_answer
    ; GetWinFlags precedes even attempting direct real-mode segments.
    call GetWinFlags
    test ax,1
    cp_need jz,cp_gate_answer
    cmp enabled_flag,1
    cp_need je,cp_gate_answer
    cmp cp_programmed,1
    cp_need je,cp_gate_answer
    cmp shadow_device.bmType,0
    cp_need je,cp_gate_answer
    cmp shadow_device.bmWidth,640
    cp_need je,cp_gate_answer
    cmp shadow_device.bmHeight,400
    cp_need je,cp_gate_answer
    cmp shadow_device.bmWidthBytes,80
    cp_need je,cp_gate_answer
    cmp word ptr shadow_device.bmPlanes,0104h
    cp_need je,cp_gate_answer
    cmp word ptr shadow_device.bmWidthPlanes,32000
    cp_need je,cp_gate_answer
    cmp word ptr shadow_device.bmWidthPlanes+2,0
    cp_need je,cp_gate_answer
    cmp shadow_device.bmScanSegment,200
    cp_need je,cp_gate_answer
    cmp shadow_device.bmFillBytes,1536
    cp_need je,cp_gate_answer
    cmp word ptr shadow_device.bmBits,0
    cp_need je,cp_gate_answer
    mov ax,seg shadow_bits
    cmp word ptr shadow_device.bmBits+2,ax
    cp_need je,cp_gate_answer
    mov bx,seg shadow_tail
    mov cx,bx
    sub cx,ax
    cmp shadow_device.bmSegmentIndex,cx
    cp_need je,cp_gate_answer
    call cp_validate_bands
    cp_need jnc,cp_gate_answer
    mov si,1
    mov ax,40h
    mov es,ax
    cmp byte ptr es:[49h],4
    jne cp_gate_answer
    cmp byte ptr es:[62h],0
    jne cp_gate_answer
    cmp word ptr es:[4eh],0
    jne cp_gate_answer
    cmp word ptr es:[63h],3d4h
    jne cp_gate_answer
    or si,2
    call CPCheckSplit
    cmp ax,0fh
    jne cp_gate_answer
    or si,4
cp_gate_answer:
    mov ax,si
cp_gate_exit:
cEnd
