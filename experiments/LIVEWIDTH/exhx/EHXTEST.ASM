.8086
tc segment para public 'CODE'
assume cs:tc,ds:tc
org 100h
entry: jmp start
include EHXSPAN.INC
okmsg db 'EHXSPAN PASS 8000 groups + 200 clipped rows + 11 edges',13,10,'$'
badmsg db 'EHXSPAN FAIL',13,10,'$'
; row, signed left, signed right, expected carry, first byte, count
edges dw 199,39,40,0,63719,1
      dw 199,39,32767,0,63719,1
      dw 199,8000h,32767,0,63680,40
      dw 0,8000h,1,0,0,1
      dw 0,1,1,1,0,0
      dw 0,40,41,1,0,0
      dw 0,8000h,8000h,1,0,0
      dw 0,1,0,1,0,0
      dw 0,5,4,1,0,0
      dw 200,0,40,1,0,0
      dw 0ffffh,0,40,1,0,0
edges_end label word
start:
    xor di,di              ; row
    xor si,si              ; independent iterative reference row start
next_row:
    xor bp,bp              ; group
next_group:
    mov ax,di
    mov bx,bp
    mov cx,bp
    inc cx
    call eh_fixed_span
    jc bad
    cmp cx,1
    jne bad
    mov dx,si
    add dx,bp
    cmp ax,dx
    jne bad
    ; Last byte of plane 3 remains in the main allocation.
    add dx,240
    cmp dx,64000
    jae bad
    inc bp
    cmp bp,40
    jb next_group
    mov ax,di
    mov bx,-1
    mov cx,41
    call eh_fixed_span
    jc bad
    cmp ax,si
    jne bad
    cmp cx,40
    jne bad
    add si,320
    inc di
    cmp di,200
    jb next_row
    mov si,offset edges
one_edge:
    mov ax,[si]
    mov bx,[si+2]
    mov cx,[si+4]
    call eh_fixed_span
    mov dx,0
    adc dx,0
    cmp dx,[si+6]
    jne bad
    cmp ax,[si+8]
    jne bad
    cmp cx,[si+10]
    jne bad
    add si,12
    cmp si,offset edges_end
    jb one_edge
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
