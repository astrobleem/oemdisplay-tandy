; SI=expected native color count, CF clear on measured match. Check observed
; BIOS/page *and* multi-register CRTC timing. Array data read is 0xff on SL/2.
t2w_live proc near
 mov ah,0fh
 int 10h
 or bh,bh
 jnz t2wl_bad
 mov bx,40h
 mov es,bx
 cmp byte ptr es:[62h],0
 jne t2wl_bad
 cmp al,es:[49h]
 jne t2wl_bad
 cmp si,2
 jne t2wl_color
 cmp al,6
 jne t2wl_bad
 mov bx,647fh                       ; CRTC 04=7f,06=64,09=1
 mov ch,1
 jmp short t2wl_read
t2wl_color:
 cmp al,10
 jne t2wl_bad
 cmp si,4
 jne t2wl_ext
 mov bx,323fh
 mov ch,3
 jmp short t2wl_read
t2wl_ext:
 cmp si,16
 jne t2wl_bad
 mov bx,0c8ffh
 xor ch,ch
t2wl_read:
 pushf
 cli
 mov dx,03d4h
 in al,dx
 push ax
 mov al,4
 out dx,al
 inc dx
 in al,dx
 cmp al,bl
 jne t2wl_wrong
 dec dx
 mov al,6
 out dx,al
 inc dx
 in al,dx
 cmp al,bh
 jne t2wl_wrong
 dec dx
 mov al,9
 out dx,al
 inc dx
 in al,dx
 cmp al,ch
 jne t2wl_wrong
 dec dx
 pop ax
 out dx,al
 popf
 clc
 ret
t2wl_wrong:
 dec dx
 pop ax
 out dx,al
 popf
t2wl_bad: stc
 ret
t2w_live endp
t2w_program proc near
 ; App/DDB/shadow survive: alter scanout hardware and destination layout only.
 mov dx,03dah
 mov al,5
 out dx,al
 mov dx,03deh
 xor al,al
 out dx,al
 cmp si,16
 je t2w_high
 cmp si,4
 je t2w_4
 mov ax,6
 int 10h
 mov t2_proj,2
 mov t2_row_bytes,80
 jmp short t2w_bank
t2w_4:
 mov ax,10
 int 10h
 mov ax,1000h
 xor bx,bx
 int 10h
 mov ax,1000h
 mov bx,0c01h
 int 10h
 mov ax,1000h
 mov bx,0a02h
 int 10h
 mov ax,1000h
 mov bx,0f03h
 int 10h
 mov ax,1001h
 xor bx,bx
 int 10h
 mov t2_proj,3
 mov t2_row_bytes,160
t2w_bank:
 mov t2_page,0b800h
 jmp t2w_verify
t2w_high:
@HIGH@
 mov t2_proj,0
 mov t2_row_bytes,320
 mov t2_page,0a000h
t2w_verify:
 call t2w_live
 ret
t2w_program endp
t2w_obs proc near
 cmp enabled_flag,0
 je t2wo_no
 cmp t2_active,640
 jne t2wo_no
 call t2_guard
 or ax,ax
 jz t2wo_no
 push si
 mov si,16
 cmp t2_proj,0
 je t2wo_high
 cmp t2_page,0b800h
 jne t2wo_bad
 mov si,2
 cmp t2_proj,2
 je t2wo_read
 mov si,4
 cmp t2_proj,3
 jne t2wo_bad
 jmp short t2wo_read
t2wo_high:
 cmp t2_page,0a000h
 jne t2wo_bad
t2wo_read:
 call t2w_live
 jc t2wo_bad
 mov ax,si
 pop si
 ret
t2wo_bad: pop si
t2wo_no: xor ax,ax
 ret
t2w_obs endp
cProc T2WideInks,<FAR,PUBLIC,WIN,PASCAL>,<bx,si,di,es>
 parmW request
cBegin
 mov ax,request
 cmp ax,1
 jne t2w_abi
 mov ax,5636h
 jmp t2w_done
t2w_abi:
 cmp ax,2
 jne t2w_ask
 mov ax,0100h
 jmp t2w_done
t2w_ask:
 cmp t2_tx,0
 jne t2w_no
 or ax,ax
 jnz t2w_req
 call t2w_obs
 jmp short t2w_done
t2w_req:
 cmp ax,0102h
 je t2w_valid
 cmp ax,0104h
 je t2w_valid
 cmp ax,0110h
 jne t2w_no
t2w_valid:
 and ax,0ffh
 mov si,ax
 call t2w_obs
 or ax,ax
 jz t2w_no
 cmp ax,si
 je t2w_done
 mov di,ax
 mov t2_tx,1
 call cursor_hide
 call t2w_program
 jnc t2w_repaint
 mov si,di
 call t2w_program
 jc t2w_unsafe
 call t2_repaint_all
 call cursor_show
 mov t2_tx,0
 jmp short t2w_no
t2w_unsafe:
 mov enabled_flag,0
 call cursor_invalidate
 call cursor_show
 mov t2_tx,0
 jmp short t2w_no
t2w_repaint:
 call t2_repaint_all
 call cursor_show
 mov t2_tx,0
 mov ax,si
 jmp short t2w_done
t2w_no: xor ax,ax
t2w_done:
cEnd
