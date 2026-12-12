.8086
tc segment para public 'CODE'
assume cs:tc,ds:tc
org 100h
entry: jmp start
include EHSOLID.INC
need macro cp
local ok
    cp ok
    jmp bad
ok:
endm
okmsg db 'EHSOLID PASS 31 cases, all bytes and both canaries',13,10,'$'
badmsg db 'EHSOLID FAIL',13,10,'$'
phase db 'A'
memblock dw 0
target dw 0
state dw 0
row dw 0
leftx dw 0
rightx dw 0
ink dw 0
failed dw 0
expected db 320 dup(0)
; row, left, right exclusive, ink, expected refusal
cases dw 0,0,320,15,0
      dw 199,0,320,0,0
      dw 199,319,320,15,0
      dw 0,0,1,0,0
      dw 99,1,2,1,0
      dw 99,2,10,2,0
      dw 99,3,10,3,0
      dw 99,4,9,4,0
      dw 99,5,8,5,0
      dw 99,6,7,6,0
      dw 99,7,10,7,0
      dw 200,0,320,1,1
      dw 0,1,321,1,1
      dw 0,9,9,1,1
      dw 0,0ffffh,1,1,1
cases_end label word
start:
    cld
    ; DOS initially gives a .COM all free paragraphs. Keep a verified stack
    ; inside the small owner before asking for a separate scratch segment.
    mov sp,0f00h
    mov ax,cs
    mov es,ax
    mov bx,0100h
    mov ah,4ah
    int 21h
    need jnc
    mov phase,'B'
    mov bx,4002
    mov ah,48h
    int 21h
    need jnc
    mov memblock,ax
    inc ax
    mov target,ax
    mov si,offset cases
    mov state,si
each_case:
    mov si,state
    mov ax,[si]
    mov row,ax
    mov ax,[si+2]
    mov leftx,ax
    mov ax,[si+4]
    mov rightx,ax
    mov ax,[si+6]
    mov ink,ax
    mov ax,[si+8]
    mov failed,ax
    call execute
    add state,10
    cmp state,offset cases_end
    jb each_case
    mov row,197
    mov leftx,5
    mov rightx,313
    mov ink,0
    mov failed,0
each_ink:
    call execute
    inc ink
    cmp ink,16
    jb each_ink
    call release
    mov dx,offset okmsg
    mov ah,9
    int 21h
    mov ax,4c00h
    int 21h

execute:
    mov phase,'C'
    mov es,target
    xor di,di
    mov ax,0a5a5h
    mov cx,32000
    rep stosw
    mov es,memblock
    xor di,di
    mov ax,03c3ch
    mov cx,8
    rep stosw
    mov es,target
    mov di,64000
    mov cx,8
    rep stosw
    mov ax,row
    mov bx,leftx
    mov cx,rightx
    mov dx,ink
    call eh_fixed_solid
    mov phase,'D'
    mov di,0
    adc di,0
    cmp di,failed
    need je
    cmp ax,row
    need je
    cmp bx,leftx
    need je
    cmp cx,rightx
    need je
    cmp dx,ink
    need je
    mov phase,'E'
    mov es,memblock
    xor di,di
    mov ax,03c3ch
    mov cx,8
    repe scasw
    need je
    mov es,target
    mov di,64000
    mov cx,8
    repe scasw
    need je
    mov ax,0a5a5h
    xor di,di
    cmp failed,0
    je valid
    mov cx,32000
    repe scasw
    need je
    ret
valid:
    push ds
    pop es
    mov di,offset expected
    mov cx,160
    rep stosw
    ; Independent per-pixel oracle, unlike byte-span masks in the writer.
    mov bp,leftx
ref_one:
    mov ax,bp
    and ax,7
    mov cl,al
    mov dl,80h
    shr dl,cl
    mov dh,dl
    not dh
    mov si,bp
    shr si,1
    shr si,1
    shr si,1
    add si,offset expected
    mov di,4
    mov ax,ink
ref_plane:
    shr al,1
    jc ref_set
    and [si],dh
    jmp short ref_next
ref_set:
    or [si],dl
ref_next:
    add si,80
    dec di
    jnz ref_plane
    inc bp
    cmp bp,rightx
    jb ref_one
    mov ax,row
    mov cx,160
    mul cx
    mov es,target
    mov cx,ax
    xor di,di
    jcxz compare
    mov ax,0a5a5h
    repe scasw
    need je
compare:
    mov phase,'F'
    mov si,offset expected
    mov cx,320
    repe cmpsb
    need je
    mov cx,64000
    sub cx,di
    shr cx,1
    jcxz case_done
    mov ax,0a5a5h
    repe scasw
    need je
case_done:
    ret
release:
    mov ax,memblock
    or ax,ax
    jz noalloc
    mov es,ax
    mov ah,49h
    int 21h
noalloc:
    ret
bad:
    call release
    mov dl,phase
    mov ah,2
    int 21h
    mov dx,offset badmsg
    mov ah,9
    int 21h
    mov ax,4c01h
    int 21h
tc ends
end entry
