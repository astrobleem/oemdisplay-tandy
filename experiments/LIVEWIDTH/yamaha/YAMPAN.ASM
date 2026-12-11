; Yamaha V6355D B800 standalone 86Box fixture only, not for real hardware.
; This data-plane prerequisite is not a Windows driver or live mode switch.
.8086
fixture segment para public 'CODE'
assume cs:fixture,ds:fixture,ss:fixture
org 100h
entry: jmp start
native_page equ 0b800h
canvas_seg dw 0
cy dw 0
py dw 0
top_y dw 0
left_groups dw 0
old_mode db 3
home_name db 'HOME.BIN',0
far_name db 'FAR.BIN',0
back_name db 'BACK.BIN',0
hold_name db 'FAR.HLD',0
hold_data db 'FAR',13,10
text_name db 'TEXT.OK',0
text_data db 'RESTORED',13,10
palette db 000h,000h,000h,005h,000h,050h,000h,055h,005h,000h,005h,005h,005h,020h,005h,055h
        db 002h,022h,002h,027h,002h,072h,002h,077h,007h,022h,007h,027h,007h,072h,007h,077h
require macro yes,no
local ok
    yes ok
    jmp no
ok:
endm
start:
    ; Require exact private-emulator marker before any video operation.
    cmp byte ptr ds:[80h],5
    require je,reject
    cmp word ptr ds:[81h],02f20h
    require je,reject
    cmp word ptr ds:[83h],0414ch
    require je,reject
    cmp byte ptr ds:[85h],42h
    require je,reject
    cli
    mov sp,offset stack_end
    sti
    push cs
    pop es
    mov bx,(stack_end-entry+100h+15)/16
    mov ah,4ah
    int 21h
    require jnc,reject
    mov bx,4000
    mov ah,48h
    int 21h
    require jnc,reject
    mov canvas_seg,ax
    mov ah,0fh
    int 10h
    cmp al,3
    jne reject
    mov old_mode,al
    call make_canvas
    call video_enter
    call show_view
    mov dx,offset home_name
    call save_page
    jc failed
    mov top_y,200
    mov left_groups,20
    call show_view
    mov dx,offset far_name
    call save_page
    jc failed
    mov dx,offset hold_name
    mov si,offset hold_data
    mov cx,5
    call marker
    jc failed
    call hold_frame
    mov top_y,0
    mov left_groups,0
    call show_view
    mov dx,offset back_name
    call save_page
    jc failed
    call video_leave
    mov ah,0fh
    int 10h
    cmp al,old_mode
    jne reject
    mov dx,offset text_name
    mov si,offset text_data
    mov cx,10
    call marker
    jc reject
    mov ax,4c00h
    int 21h
failed:
    call video_leave
reject:
    mov ax,4c01h
    int 21h

make_canvas proc near
    ; Four 40-byte planes per 320-pixel row. 400 rows total 64,000 bytes.
    mov ax,canvas_seg
    mov es,ax
    xor di,di
    mov cy,0
yc_row:
    mov ax,cy
    xor dx,dx
    mov bx,13
    div bx
    mov bx,ax
    shl ax,1
    add ax,bx
    inc ax
    mov bl,al
    mov cx,40
yc_group:
    mov al,0aah
    test bl,4
    jnz yc_0
    not al
yc_0:
    mov es:[di],al
    mov al,0aah
    test bl,2
    jnz yc_1
    not al
yc_1:
    mov es:[di+40],al
    mov al,0aah
    test bl,1
    jnz yc_2
    not al
yc_2:
    mov es:[di+80],al
    mov al,0aah
    test bl,8
    jnz yc_3
    not al
yc_3:
    mov es:[di+120],al
    inc di
    add bl,5
    loop yc_group
    add di,120
    inc cy
    cmp cy,400
    jb yc_row
    ret
make_canvas endp

; Exact established packed presentation order, four planes weigh 4 2 1 8.
ynibble macro
    xor al,al
    shl dh,1
    rcl al,1
    shl ah,1
    rcl al,1
    shl bl,1
    rcl al,1
    shl bh,1
    rcl al,1
endm

show_view proc near
    push ds
    mov ax,cs:canvas_seg
    mov ds,ax
    mov ax,native_page
    mov es,ax
    mov word ptr cs:py,0
    cld
yv_row:
    mov ax,cs:py
    add ax,cs:top_y
    mov bx,160                       ; logical 320 px x 4 planes
    mul bx
    mov si,ax
    add si,cs:left_groups
    mov ax,cs:py
    mov di,ax
    and di,1
    mov cl,13
    shl di,cl
    shr ax,1
    mov bx,80                        ; native 160 packed pixels
    mul bx
    add di,ax
    mov cx,20
yv_group:
    mov ah,[si]
    mov bl,[si+40]
    mov bh,[si+80]
    mov dh,[si+120]
    rept 4
      ynibble
      shl al,1
      shl al,1
      shl al,1
      shl al,1
      mov dl,al
      ynibble
      or al,dl
      stosb
    endm
    inc si
    dec cx
    jz yv_group_done
    jmp yv_group
yv_group_done:
    inc word ptr cs:py
    cmp word ptr cs:py,200
    jae yv_done
    jmp yv_row
yv_done:
    pop ds
    ret
show_view endp

video_enter proc near
    mov ax,0004h
    int 10h
    pushf
    cli
    mov dx,03d8h
    mov al,04ah
    out dx,al
    mov dx,03d9h
    xor al,al
    out dx,al
    mov dx,03ddh
    mov al,040h
    out dx,al
    mov dx,03deh
    mov si,offset palette
    mov cx,32
pal_loop:
    mov al,cs:[si]
    out dx,al
    inc si
    loop pal_loop
    mov dx,03ddh
    mov al,080h
    out dx,al
    popf
    ret
video_enter endp

video_leave proc near
    pushf
    cli
    mov dx,03ddh
    mov al,080h
    out dx,al
    popf
    mov al,old_mode
    xor ah,ah
    int 10h
    ret
video_leave endp

save_page proc near
    push ds
    xor cx,cx
    mov ah,3ch
    int 21h
    jc save_bad
    mov bx,ax
    mov ax,native_page
    mov ds,ax
    xor dx,dx
    mov cx,4000h
    mov ah,40h
    int 21h
    jc save_abort
    cmp ax,4000h
    jne save_abort
    mov ah,3eh
    int 21h
    jc save_bad
    pop ds
    clc
    ret
save_abort:
    mov ah,3eh
    int 21h
save_bad:
    pop ds
    stc
    ret
save_page endp

marker proc near
    push cx
    xor cx,cx
    mov ah,3ch
    int 21h
    pop cx
    jc mark_bad
    mov bx,ax
    mov dx,si
    mov ah,40h
    int 21h
    jc mark_abort
    cmp ax,cx
    jne mark_abort
    mov ah,3eh
    int 21h
    ret
mark_abort:
    mov ah,3eh
    int 21h
mark_bad:
    stc
    ret
marker endp

hold_frame proc near
    xor ah,ah
    int 1ah
    mov bx,dx
hold_tick:
    hlt
    xor ah,ah
    int 1ah
    sub dx,bx
    cmp dx,320
    jb hold_tick
    ret
hold_frame endp
stack_space db 512 dup(0)
stack_end label word
fixture ends
end entry
