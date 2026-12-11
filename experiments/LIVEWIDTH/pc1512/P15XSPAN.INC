; Native PC1512 two-resolution presentation; one stable FOUR-colour surface.
; 640: native planar mode 06 with physical B/G/R/I; 320: CGA packed mode 04.
; Shared logical palette indices 0/1/2/3 map to black/light cyan/light magenta/white.
; AX=320/640 DX=row BX=first eight-pixel column CX=count DS:SI=row containing
; the two index planes (low @0, high @80). Rejected calls perform no video I/O.
; On native 640 the B/I plane bit is low|high, G=low, R=high.
p15_xspan proc near
 push bp
 push si
 push di
 push bx
 push cx
 push dx
 push es
 cmp dx,200
 jae p15x_bad_entry
 cmp ax,640
 je p15x_hi_len
 cmp ax,320
 jne p15x_bad_entry
 mov bp,40
 jmp short p15x_bound
p15x_bad_entry:
 stc
 jmp p15x_done
p15x_hi_len:
 mov bp,80
p15x_bound:
 cmp bx,bp
 jae p15x_bad_entry
 sub bp,bx
 cmp cx,bp
 jbe p15x_clipped
 mov cx,bp
p15x_clipped:
 or cx,cx
 jnz p15x_nonempty
 clc
 jmp p15x_done
p15x_nonempty:
 mov bp,ax
 mov ax,0b800h
 mov es,ax
 mov ax,dx
 and ax,1
 mov di,ax
 push cx
 mov cl,13
 shl di,cl
 pop cx
 mov ax,dx
 shr ax,1
 mov dx,80
 mul dx
 add di,ax
 add si,bx
 add di,bx
 cld
 cmp bp,640
 je p15x_hi
 add di,bx                      ; two packed bytes per eight low-res pixels
p15x_low:
 mov dl,[si]
 mov dh,[si+80]
 xor ax,ax
 mov bl,8
p15x_each:
 shl dh,1
 rcl ax,1
 shl dl,1
 rcl ax,1
 dec bl
 jnz p15x_each
 xchg ah,al
 stosw
 inc si
 loop p15x_low
 clc
 jmp short p15x_done
p15x_hi:
 mov dx,3ddh
 mov al,2
 out dx,al                       ; green plane is the low index bit
 push cx
 push si
 push di
 rep movsb
 pop di
 pop si
 pop cx
 mov al,4
 out dx,al                       ; red plane is the high index bit
 push cx
 push si
 push di
 add si,80
 rep movsb
 pop di
 pop si
 pop cx
 mov al,9
 out dx,al                       ; blue and intensity both track low OR high
p15x_or:
 mov al,[si]
 or al,[si+80]
 stosb
 inc si
 loop p15x_or
 mov al,0fh
 out dx,al
 clc
p15x_done:
 pop es
 pop dx
 pop cx
 pop bx
 pop di
 pop si
 pop bp
 ret
p15_xspan endp
