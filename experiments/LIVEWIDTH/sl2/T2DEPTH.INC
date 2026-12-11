; Active native BIOS mode AX=04h,06h,0Ah (extension bit off).
; Same frozen 4-plane Windows-format backing row DS:SI; BX first group of
; 8 X pixels, CX count, DX row. Caller first verifies SL/2 and reservation.
t2_depth_span proc near
 push bp
 push si
 push di
 push dx
 push cx
 push bx
 push es
 mov bp,ax
 cmp dx,200
 jae t2d_bad0
 cmp bp,4
 je t2d_40
 cmp bp,10
 je t2d_80
 cmp bp,6
 je t2d_80
t2d_bad0:
 stc
 jmp t2d_done
t2d_40:
 mov ax,40
 jmp short t2d_count
t2d_80:
 mov ax,80
t2d_count:
 cmp bx,ax
 jae t2d_bad0
 sub ax,bx
 cmp cx,ax
 jbe t2d_clip
 mov cx,ax
t2d_clip:
 or cx,cx
 jnz t2d_valid
 clc
 jmp t2d_done
t2d_valid:
 mov ax,0b800h
 mov es,ax
 push cx
 mov ax,dx
 cmp bp,10
 je t2d_fourbanks
 and ax,1
 mov di,ax
 shr dx,1
 mov ax,80
 jmp short t2d_offset
t2d_fourbanks:
 and ax,3
 mov di,ax
 shr dx,1
 shr dx,1
 mov ax,160
t2d_offset:
 mov cl,13
 shl di,cl
 mul dx
 add di,ax
 pop cx
 cmp bp,4
 jne t2d_hi
 call p15_project4             ; CGA black/cyan/magenta/white
 jmp short t2d_done
t2d_hi:
 add si,bx
 add di,bx
 cld
 cmp bp,6
 je t2d_mono
 add di,bx
t2d_pair:
 mov al,[si]                  ; physical index bit zero = R
 mov ah,al
 not ah
 or ah,[si+160]               ; index bit one = G & (!R | B)
 and ah,[si+80]
 stosw                        ; two adjacent bit-plane bytes, never packed CGA
 inc si
 loop t2d_pair
 jmp short t2d_ok
t2d_mono:
 mov al,[si]                  ; RGB/I source, nearest black or white
 mov ah,al
 and al,[si+80]
 or ah,[si+80]
 mov dl,[si+160]
 mov dh,dl
 or dl,[si+240]
 and dh,[si+240]
 and al,dl
 and ah,dh
 or al,ah                     ; 3 or more asserted bits
 stosb
 inc si
 loop t2d_mono
t2d_ok:
 clc
t2d_done:
 pop es
 pop bx
 pop cx
 pop dx
 pop di
 pop si
 pop bp
 ret
t2_depth_span endp
