; PC1 B000 modeled lab only. No detection, mode changes or hardware release.
; DS:SI = caller-owned 320x240 planar canvas (P0..P3 per row, 40 bytes
; each, permanent 160-byte stride). AX=x, DX=y. Caller exclusively owns
; an already configured PC1 160x200x16 scanout. No other state changes.
; CF=1 for unarmed, out of bounds or source wrapping, with zero VRAM writes.
; Serial/non-reentrant. Port-specific adapter code must prove readiness first.
P1STRIDE equ 160
P1PLANEB equ 40
P1TOTAL equ 38400
P1VMEM equ 0b000h
P1Load macro reg,delta
local aligned
    mov ah,[si+delta]
    or cl,cl
    jz aligned
    mov al,[si+delta+1]
    shl ax,cl
aligned:
    mov reg,ah
endm
P1Pixel macro
    shl bh,1
    rcl al,1
    shl bl,1
    rcl al,1
    shl dh,1
    rcl al,1
    shl dl,1
    rcl al,1
endm
p1armed db 0
p1shift db 0
p1groups db 0
p1line dw 0
p1row dw 0
P1Project proc near
    cmp byte ptr cs:p1armed,1
    jne p1no
    cmp ax,160
    ja p1no
    cmp dx,40
    ja p1no
    cmp si,6a00h ; 64 KiB minus P1TOTAL, no 16-bit assembler overflow
    jbe p1accepted
p1no:
    stc
    ret
p1accepted:
    pushf
    push ax
    push bx
    push cx
    push dx
    push si
    push di
    push es
    cld
    mov cx,ax
    and cl,7
    mov cs:p1shift,cl
    mov cl,3
    shr ax,cl
    add si,ax
    mov ax,dx
    mov cx,P1STRIDE
    mul cx
    add si,ax
    mov cs:p1row,si
    xor ax,ax
    mov cs:p1line,ax
    mov ax,P1VMEM
    mov es,ax
p1outrow:
    mov ax,cs:p1line
    shr ax,1
    mov bx,0
    jnc p1even
    mov bx,2000h
p1even:
    mov cx,80
    mul cx
    add ax,bx
    mov di,ax
    mov si,cs:p1row
    mov byte ptr cs:p1groups,20
    mov cl,cs:p1shift
p1outgroup:
    P1Load dl,0
    P1Load dh,40
    P1Load bl,80
    P1Load bh,120
    rept 4
        xor al,al
        P1Pixel
        P1Pixel
        stosb
    endm
    inc si
    dec byte ptr cs:p1groups
    jz p1next
    jmp p1outgroup
p1next:
    add word ptr cs:p1row,P1STRIDE
    inc word ptr cs:p1line
    cmp word ptr cs:p1line,200
    je p1done
    jmp p1outrow
p1done:
    pop es
    pop di
    pop si
    pop dx
    pop cx
    pop bx
    pop ax
    popf
    clc
    ret
P1Project endp
