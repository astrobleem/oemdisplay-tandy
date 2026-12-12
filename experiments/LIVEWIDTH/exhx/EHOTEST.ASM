.8086
tc segment para public 'CODE'
assume cs:tc,ds:tc
org 100h
entry: jmp start
include EHOGATE.INC
okmsg db 'EHOUTPUT PASS 65536 style words; two inert markers',13,10,'$'
badmsg db 'EHOUTPUT FAIL',13,10,'$'
start:
    xor si,si
next_style:
    mov ax,si
    call eh_fixed_output
    cmp si,80
    je expect_marker
    cmp si,81
    je expect_marker
    or ax,ax
    jne bad
    jmp short advance
expect_marker:
    cmp ax,0ffffh
    jne bad
advance:
    inc si
    jnz next_style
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
