.8086
tc segment para public 'CODE'
assume cs:tc,ds:tc
org 100h
entry: jmp start
include EHDCLIP.INC
okmsg db 'EHDCLIP PASS 128000 checks + 15 edges',13,10,'$'
badmsg db 'EHDCLIP FAIL',13,10,'$'
; input BX, expected after right, expected after bottom
cliptable dw 8000h,8000h,8000h
          dw 0ffffh,0ffffh,0ffffh
          dw 0,0,0
          dw 199,199,199
          dw 200,200,200
          dw 201,201,200
          dw 320,320,200
          dw 321,320,200
          dw 32767,320,200
clipend label word
; x,y,count: all should refuse
denied dw 320,199,1
       dw 0,200,1
       dw 0ffffh,1,1
       dw 0,0ffffh,1
       dw 0,0,0ffffh
deniedend label word
start:
    xor di,di
next_row:
    xor si,si
    mov bp,320
next_x:
    mov ax,si
    mov dx,di
    mov cx,bp
    call eh_dib_row
    jc bad
    cmp ax,si
    jne bad
    cmp dx,di
    jne bad
    cmp cx,bp
    jne bad
    inc cx
    call eh_dib_row
    jnc bad
    inc si
    dec bp
    jnz next_x
    inc di
    cmp di,200
    jb next_row
    mov si,offset cliptable
cnext:
    mov bx,[si]
    call eh_dib_right
    cmp bx,[si+2]
    jne bad
    mov bx,[si]
    call eh_dib_bottom
    cmp bx,[si+4]
    jne bad
    add si,6
    cmp si,offset clipend
    jb cnext
    mov si,offset denied
dnext:
    mov ax,[si]
    mov dx,[si+2]
    mov cx,[si+4]
    call eh_dib_row
    jnc bad
    add si,6
    cmp si,offset deniedend
    jb dnext
    ; Count zero is an additional explicit refusal.
    xor ax,ax
    xor dx,dx
    xor cx,cx
    call eh_dib_row
    jnc bad
    mov dx,offset okmsg
    mov ah,9
    int 21h
    mov ax,4c00h
    int 21h
bad:
    mov dx,offset badmsg
    mov ah,9
    int 21h
    mov ax,4c01h
    int 21h
tc ends
end entry
