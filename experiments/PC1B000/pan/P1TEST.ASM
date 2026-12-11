; Private DOS fixture for modified PC1 B000 aperture model only.
.8086
code segment para public 'CODE'
assume cs:code,ds:code,es:code,ss:code
org 100h
entry:
    jmp start
include P1PAN.INC

canvasfn db 'CANVAS.BIN',0
againfn db 'CANCHK.BIN',0
beforefn db 'TEXT0.BIN',0
afterfn db 'TEXT1.BIN',0
firstfn db 'PAN0.BIN',0
shiftfn db 'PAN1.BIN',0
edgefn db 'PAN2.BIN',0
badfn db 'PANBAD.BIN',0
lastfn db 'PAN3.BIN',0
receiptfn db 'P1RES.BIN',0
receipt db 'P1P1'
dos_mode db 0
dos_width db 0
dos_shape dw 0
dos_cur dw 0
text_mode db 0
text_width db 0
text_shape dw 0
text_cur dw 0
receipt_size equ $-receipt
graphics db 0
palette db 0,00h,0,05h,0,50h,0,55h,5,00h,5,05h,5,20h,5,55h
        db 2,22h,2,27h,2,72h,2,77h,7,22h,7,27h,7,72h,7,77h

; Read exact length into ES:DI; near 8086 DOS, local file only.
loadfile proc near
    mov ax,3d00h
    int 21h
    jc ioend
    mov bx,ax
    push cx
    push ds
    push es
    pop ds
    mov dx,di
    mov ah,3fh
    int 21h
    pop ds
    pop cx
    jc short iofail
    cmp ax,cx
    jne short iofail
    mov ah,3eh
    int 21h
ioend:
    ret
loadfile endp

; Write exact length from ES:DI; preserves error across close.
savefile proc near
    push cx
    xor cx,cx
    mov ah,3ch
    int 21h
    pop cx
    jc short saveend
    mov bx,ax
    push cx
    push ds
    push es
    pop ds
    mov dx,di
    mov ah,40h
    int 21h
    pop ds
    pop cx
    jc short iofail
    cmp ax,cx
    jne short iofail
    mov ah,3eh
    int 21h
saveend:
    ret
iofail:
    mov ah,3eh
    int 21h
    stc
    ret
savefile endp

savevram proc near
    mov ax,P1VMEM
    mov es,ax
    xor di,di
    mov cx,4000h
    jmp savefile
savevram endp

waitshot proc near
    xor ah,ah
    int 1ah
    mov bx,dx
shotwait:
    xor ah,ah
    int 1ah
    sub dx,bx
    cmp dx,54
    jb shotwait
    ret
waitshot endp

enter proc near
    mov ax,4
    push ds
    int 10h
    pop ds
    mov graphics,1
    pushf
    cli
    mov dx,03d8h
    mov al,4ah
    out dx,al
    inc dx
    xor al,al
    out dx,al
    mov dx,03ddh
    mov al,40h
    out dx,al
    inc dx
    mov si,offset palette
    mov cx,32
writepal:
    mov al,[si]
    out dx,al
    inc si
    loop writepal
    dec dx
    mov al,80h
    out dx,al
    popf
    mov ah,0fh
    int 10h
    cmp al,4
    je moderead
    stc
    ret
moderead:
    mov p1armed,1
    clc
    ret
enter endp

restore proc near
    mov p1armed,0
    mov dx,03ddh
    mov al,80h
    out dx,al
    xor ah,ah
    mov al,dos_mode
    push ds
    int 10h
    pop ds
    mov graphics,0
    mov dx,offset beforefn
    mov ax,P1VMEM
    mov es,ax
    xor di,di
    mov cx,4000h
    call loadfile
    jc restore_fail
    mov ah,1
    mov cx,dos_shape
    int 10h
    mov ah,2
    xor bh,bh
    mov dx,dos_cur
    int 10h
    mov ah,0fh
    int 10h
    mov text_mode,al
    mov text_width,ah
    or bh,bh
    jnz restore_fail
    mov ah,3
    int 10h
    mov text_shape,cx
    mov text_cur,dx
    mov dx,offset afterfn
    call savevram
    ret
restore_fail:
    stc
    ret
restore endp

render proc near
    mov si,offset canvas
    call P1Project
    ret
render endp

start:
    push cs
    pop ds
    push cs
    pop es
    mov ah,0fh
    int 10h
    mov dos_mode,al
    mov dos_width,ah
    cmp ax,5003h
    jne start_fail
    or bh,bh
    jnz start_fail
    mov ah,3
    int 10h
    mov dos_shape,cx
    mov dos_cur,dx
    mov di,offset canvas
    mov dx,offset canvasfn
    mov cx,P1TOTAL
    call loadfile
    jc start_fail
    mov dx,offset beforefn
    call savevram
    jc start_fail
    call enter
    jnc ready
start_fail:
    jmp fail
ready:
    mov ax,P1VMEM
    mov es,ax
    xor di,di
    cld
    mov ax,0c37dh
    mov cx,2000h
    rep stosw

    xor ax,ax
    xor dx,dx
    call render
    jc midfail
    mov dx,offset firstfn
    call savevram
    jc midfail
    call waitshot

    mov ax,7
    mov dx,13
    call render
    jc midfail
    mov dx,offset shiftfn
    call savevram
    jc midfail
    call waitshot

    mov ax,160
    mov dx,40
    call render
    jc midfail
    mov dx,offset edgefn
    call savevram
    jc midfail
    call waitshot
    jmp short negatives
midfail:
    jmp fail
negatives:
    mov ax,161
    xor dx,dx
    call render
    jnc fail
    mov ax,159
    mov dx,41
    call render
    jnc fail
    xor ax,ax
    xor dx,dx
    mov si,6a01h
    call P1Project
    jnc fail
    mov p1armed,0
    call render
    jnc fail
    mov dx,offset badfn
    call savevram
    jc fail

    mov p1armed,1
    xor ax,ax
    xor dx,dx
    call render
    jc fail
    mov dx,offset lastfn
    call savevram
    jc fail
    call waitshot

    push cs
    pop es
    mov di,offset canvas
    mov dx,offset againfn
    mov cx,P1TOTAL
    call savefile
    jc fail
    call restore
    jc fail
    push cs
    pop es
    mov di,offset receipt
    mov dx,offset receiptfn
    mov cx,receipt_size
    call savefile
    jc fail
    mov ax,4c00h
    int 21h
fail:
    cmp graphics,0
    je quitbad
    call restore
quitbad:
    mov ax,4c01h
    int 21h
canvas db P1TOTAL dup (?)
code ends
end entry
