; Private same-geometry ABI, distinct from @510 width protocol.
; query 0 = existing native profile ID (04h/09h), 1 = signature, 2 = ABI.
; target 104h/109h returns confirmed physical mode, never a logical colour.
; The GDI PDEVICE and 64K source shadow are deliberately never changed.
t2p_obs proc near
 xor ax,ax
 cmp enabled_flag,0
 je t2po_ret
 cmp t2_active,320
 jne t2po_ret
 cmp t2_page,0b800h
 jne t2po_ret
 call t2_guard
 or ax,ax
 jz t2po_ret
 mov ah,0fh
 int 10h
 or bh,bh
 jnz t2po_bad
 mov bx,40h
 mov es,bx
 cmp byte ptr es:[62h],0
 jne t2po_bad
 cmp al,es:[49h]
 jne t2po_bad
 xor ah,ah
 cmp t2_proj,0
 jne t2po_lo
 cmp ax,9
 je t2po_ret
 jmp short t2po_bad
t2po_lo:
 cmp ax,4
 je t2po_ret
t2po_bad: xor ax,ax
t2po_ret: ret
t2p_obs endp
t2p_program proc near
 ; SI is requested BIOS mode; restore FAIL on unexpected mode/page.
 mov ax,si
 int 10h
 mov ah,0fh
 int 10h
 xor ah,ah
 cmp ax,si
 jne t2pp_bad
 or bh,bh
 jnz t2pp_bad
 cmp si,4
 jne t2pp_hi
 mov ax,0b00h
 mov bx,0010h
 int 10h
 mov ax,0b00h
 mov bx,0101h
 int 10h
 mov t2_proj,1
 mov t2_row_bytes,80
 jmp short t2pp_confirm
t2pp_hi:
 xor bx,bx
t2pp_pal:
 mov bh,bl
 mov ax,1000h
 int 10h
 inc bl
 cmp bl,16
 jb t2pp_pal
 mov t2_proj,0
 mov t2_row_bytes,160
t2pp_confirm:
 call t2p_obs
 cmp ax,si
 jne t2pp_bad
 clc
 ret
t2pp_bad: stc
 ret
t2p_program endp
cProc T2ModeProfile,<FAR,PUBLIC,WIN,PASCAL>,<bx,si,di,es>
 parmW request
cBegin
 mov ax,request
 cmp ax,1
 jne t2p_qabi
 mov ax,5634h
 jmp t2p_done
t2p_qabi:
 cmp ax,2
 jne t2p_current
 mov ax,0100h
 jmp t2p_done
t2p_current:
 cmp t2_tx,0
 jne t2p_no
 or ax,ax
 jnz t2p_req
 call t2p_obs
 jmp t2p_done
t2p_req:
 cmp ax,0104h
 je t2p_valid
 cmp ax,0109h
 jne t2p_no
t2p_valid:
 and ax,0ffh
 mov si,ax
 call t2p_obs
 or ax,ax
 jz t2p_no
 cmp ax,si
 je t2p_done
 mov di,ax
 mov t2_tx,1
 call cursor_hide
 call t2p_program
 jnc t2p_refresh
 mov si,di
 call t2p_program
 jc t2p_unknown
 call t2_repaint_all
 call cursor_show
 mov t2_tx,0
 jmp short t2p_no
t2p_unknown:
 ; Neither the requested mode nor rollback could be observed. Stop writes;
 ; Windows exit/Disable still restores the original text mode and selector.
 mov enabled_flag,0
 call cursor_invalidate
 call cursor_show
 mov t2_tx,0
 jmp short t2p_no
t2p_refresh:
 call t2_repaint_all
 call cursor_show
 mov t2_tx,0
 mov ax,si
 jmp short t2p_done
t2p_no:
 xor ax,ax
t2p_done:
cEnd
