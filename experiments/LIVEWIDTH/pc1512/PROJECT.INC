; Project one immutable four-plane Windows DDB span (R,G,B,I) to a packed
; 320-mode scratch row. Input DS:SI = start of source row, planes 80 bytes
; apart, ES:DI = full 80-byte output row; BX=first group of 8px, CX=count.
; Output CF; clips to 320px, no implicit aperture or register access, no data conversion in
; place, identical backing data can be re-presented at native 640x16.
; Boolean mapping is legacy MODECOL.nearest_index over all 16 DDK RGBs.
p15_project4 proc near
 cmp bx,40
 jae p15pj_bad
 jcxz p15pj_ok
 push bp
 push si
 push di
 push bx
 push cx
 push dx
 mov ax,40
 sub ax,bx
 cmp cx,ax
 jbe p15pj_count
 mov cx,ax
p15pj_count:
 add si,bx
 add di,bx
 add di,bx
 mov bp,cx
 cld
p15pj_group:
 ; Parallel projection for eight independent pixels. RGB/I are intact in
 ; the source; X=R&G&I, idx0=(G&B)|X, idx1=(R&B)|X. These boolean
 ; functions exactly match nearest_index with the four physical colours.
 mov al,[si]
 mov ah,[si+80]
 mov dl,al
 and dl,ah
 and dl,[si+240]                ; common brightness term
 and al,[si+160]
 and ah,[si+160]
 or al,dl                      ; high index bits, 8 pixels
 or ah,dl                      ; low index bits, 8 pixels
 mov dx,ax
 mov cl,4
 shr al,cl
 shr ah,cl
 xor bx,bx
 mov bl,al
 mov al,cs:p15_spread[bx]
 shl al,1
 mov bl,ah
 or al,cs:p15_spread[bx]
 stosb
 mov ax,dx
 and ax,0f0fh
 mov bl,al
 mov al,cs:p15_spread[bx]
 shl al,1
 mov bl,ah
 or al,cs:p15_spread[bx]
 stosb
 inc si
 dec bp
 jnz p15pj_group
 pop dx
 pop cx
 pop bx
 pop di
 pop si
 pop bp
p15pj_ok:
 clc
 ret
p15pj_bad:
 stc
 ret
p15_project4 endp
p15_spread db 0,1,4,5,16,17,20,21,64,65,68,69,80,81,84,85
