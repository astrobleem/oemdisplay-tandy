.8086
tc segment para public 'CODE'
assume cs:tc,ds:tc
org 100h
entry: jmp start
include EHSCAN.INC
okmsg db 'EHSCAN PASS 128000 interval checks + 12 list cases',13,10,'$'
badmsg db 'EHSCAN FAIL',13,10,'$'
points dw 0ffffh,0,0,1
longlist dw 0ffffh,199
         dw 126 dup(0)
okowner dw 0ffffh,199,0,8,8,320
overlap dw 0ffffh,199,0,8,7,320
reversed dw 0ffffh,100,3,2
negative dw 0ffffh,0,0ffffh,2
badrow dw 0ffffh,200,0,40
start:
    xor di,di
rows:
    xor bp,bp
cols:
    mov word ptr [points+2],di
    mov word ptr [points+4],bp
    mov ax,bp
    inc ax
    mov word ptr [points+6],ax
    mov si,offset points
    mov cx,2
    mov dx,8
    call eh_fixed_scanlist
    jnc ok1
    jmp bad
ok1:
    mov word ptr [points+6],321
    call eh_fixed_scanlist
    jc ok2
    jmp bad
ok2:
    inc bp
    cmp bp,320
    jb cols
    inc di
    cmp di,200
    jb rows

    mov si,offset longlist+4
    xor ax,ax
makelong:
    mov [si],ax
    inc ax
    mov [si+2],ax
    add si,4
    cmp ax,63
    jb makelong
    mov si,offset longlist
    mov cx,64
    mov dx,256
    call accept
    mov cx,65
    mov dx,260
    call reject
    mov si,offset okowner
    mov cx,3
    mov dx,12
    call accept
    mov si,offset overlap
    call reject
    mov si,offset reversed
    mov cx,2
    mov dx,8
    call reject
    mov si,offset negative
    call reject
    mov si,offset badrow
    call reject
    mov cx,1
    mov dx,4
    call reject
    mov cx,2
    mov dx,7
    call reject
    mov si,0fffdh
    mov dx,8
    call reject
    mov si,offset okowner
    mov dx,0
    call reject
    mov cx,0
    mov dx,0
    call reject
    mov dx,offset okmsg
    mov ah,9
    int 21h
    mov ax,4c00h
    int 21h
accept:
    call eh_fixed_scanlist
    jnc proof
    jmp bad
reject:
    call eh_fixed_scanlist
    jnc bad
proof:
    ret
bad:
    mov dx,offset badmsg
    mov ah,9
    int 21h
    mov ax,4c01h
    int 21h
tc ends
end entry
