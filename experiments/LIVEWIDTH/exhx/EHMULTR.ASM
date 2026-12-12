.8086
tc segment para public 'CODE'
assume cs:tc,ds:tc
org 100h
entry: jmp start
include EHSCAN.INC
include EHSOLID.INC
include EHMULTI.INC
need macro cp
local ok
    cp ok
    jmp bad
ok:
endm
okmsg db 'EHMULTI PASS 23 cases: whole image, input and guards',13,10,'$'
badmsg db 'EHMULTI FAIL',13,10,'$'
phase db 'A'
memblock dw 0
target dw 0
state dw 0
ink dw 0
listptr dw 0
pairs dw 0
nbytes dw 0
failed dw 0
row dw 0
leftx dw 0
rightx dw 0
remaining dw 0
source db 256 dup(0)
expected db 320 dup(0)
multilist dw 0ffffh,199,0,1,7,9,15,17,319,320
maxlist dw 0ffffh,4
        dw 126 dup(0)
badend dw 0ffffh,199,0,1,7,9,15,17,319,321
overlap dw 0ffffh,199,0,1,7,9,15,17,16,19
reverse dw 0ffffh,199,0,1,7,9,15,17,30,29
lateempty dw 0ffffh,199,0,1,7,9,15,17,30,30
; pointer, record count, byte length, ink, expected refusal
cases dw offset maxlist,64,256,15,0
      dw offset badend,5,20,15,1
      dw offset overlap,5,20,15,1
      dw offset reverse,5,20,15,1
      dw offset lateempty,5,20,15,1
      dw offset multilist,5,19,15,1
      dw offset multilist,5,20,16,1
cases_end label word
start:
    cld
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
    mov si,offset maxlist+4
    xor ax,ax
makelong:
    mov [si],ax
    inc ax
    mov [si+2],ax
    add si,4
    cmp ax,63
    jb makelong
    mov state,offset cases
each_case:
    mov si,state
    mov ax,[si]
    mov listptr,ax
    mov ax,[si+2]
    mov pairs,ax
    mov ax,[si+4]
    mov nbytes,ax
    mov ax,[si+6]
    mov ink,ax
    mov ax,[si+8]
    mov failed,ax
    call execute
    add state,10
    cmp state,offset cases_end
    jb each_case
    mov listptr,offset multilist
    mov pairs,5
    mov nbytes,20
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
    ; Preserve the entire nominal input (even for the short-length refusal).
    mov phase,'C'
    push ds
    pop es
    mov si,listptr
    mov di,offset source
    mov cx,pairs
    shl cx,1
    rep movsw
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
    mov ax,ink
    mov si,listptr
    mov cx,pairs
    mov dx,nbytes
    ; Even if the client sets DF, the private copy works and restores it.
    std
    call eh_fixed_multi
    pushf
    pop di
    cld
    mov phase,'D'
    test di,0400h
    need jnz
    and di,1
    cmp di,failed
    need je
    cmp ax,ink
    need je
    cmp si,listptr
    need je
    cmp cx,pairs
    need je
    cmp dx,nbytes
    need je
    push ds
    pop es
    mov di,offset source
    mov cx,pairs
    shl cx,1
    repe cmpsw
    need je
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
    mov phase,'E'
    push ds
    pop es
    mov di,offset expected
    mov cx,160
    rep stosw
    mov bx,listptr
    mov ax,[bx+2]
    mov row,ax
    add bx,4
    mov ax,pairs
    dec ax
    mov remaining,ax
ref_interval:
    mov ax,[bx]
    mov leftx,ax
    mov ax,[bx+2]
    mov rightx,ax
    mov bp,leftx
    ; Independent pixel-by-pixel oracle. The writer uses byte masks.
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
    add bx,4
    dec remaining
    jnz ref_interval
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
