"""Private control-panel hooks; parameterize only the data witnessed at startup."""
def driver(s,once):
    s=once(s,'public t2_active,t2_row_bytes,t2_page','''t2_calls dw 0
t2_on dw 0
t2_off dw 0
t2_first dw 4 dup(0)
t2_last dw 4 dup(0)
public t2_active,t2_row_bytes,t2_page''')
    s=once(s,'    mov es:[di+8],ax              ; GDIINFO.dpHorzRes, caller-owned','''    mov es:[di+8],ax              ; GDIINFO.dpHorzRes, caller-owned
    mov es:[di].dpMLoVpt,ax
    mov es:[di].dpMHiVpt,ax
    inc t2_calls
    mov ax,[bp+2]
    mov t2_last[0],ax
    mov ax,[bp+4]
    mov t2_last[2],ax
    mov t2_last[4],di
    mov ax,es
    mov t2_last[6],ax
    cmp t2_calls,1
    jne t2_late_call
    mov t2_first[6],ax
    mov ax,t2_last[0]
    mov t2_first[0],ax
    mov ax,t2_last[2]
    mov t2_first[2],ax
    mov t2_first[4],di
t2_late_call:''')
    s=once(s,'t2_allowed:\n','t2_allowed:\n    inc t2_on\n')
    s=once(s,'    mov word ptr diag_markers+2,2222h','    mov word ptr diag_markers+2,2222h\n    inc t2_off')
    s=once(s,'cProc T2ModeWidth,<FAR,PUBLIC,WIN,PASCAL>','cProc T2ModeWidth,<FAR,PUBLIC,WIN,PASCAL>,<bx,es>')
    s=once(s,'    or ax,ax\n    jz t2_query_width\n    cmp enabled_flag,0','''    or ax,ax
    jnz t2_not_default
    jmp t2_query_width
t2_not_default:
    cmp ax,1
    jne t2_not_1
    mov ax,t2_calls
    jmp t2_set_done
t2_not_1:
    cmp ax,2
    jne t2_not_2
    mov ax,t2_on
    jmp t2_set_done
t2_not_2:
    cmp ax,3
    jne t2_not_3
    mov ax,t2_off
    jmp t2_set_done
t2_not_3:
    cmp ax,10
    jb t2_other
    cmp ax,18
    jae t2_other
    sub ax,10
    mov bx,ax
    shl bx,1
    mov ax,t2_first[bx]
    jmp t2_set_done
t2_other:
    cmp ax,20
    jne t2_not_mask
    mov ax,7                       ; native widths 160/320/640, all sixteen inks
    jmp t2_set_done
t2_not_mask:
    cmp ax,21
    jne t2_not_abi
    mov ax,0100h                   ; explicit private tri-width profile v1.0
    jmp t2_set_done
t2_not_abi:
    cmp ax,19
    jne t2_not_sig
    mov ax,5632h
    jmp t2_set_done
t2_not_sig:
    cmp ax,18
    jne t2_try_change
    cmp enabled_flag,0
    je t2_set_no
    call t2_guard
    or ax,ax
    jz t2_set_no
    mov ax,40h
    mov es,ax
    mov al,es:[49h]
    mov bx,t2_active
    cmp bx,640
    jne t2_validate_low
    cmp al,0ah
    jne t2_set_no
    cmp t2_page,0a000h
    jne t2_set_no
    jmp short t2_query_width
t2_validate_low:
    cmp bx,320
    je t2_validate_09
    cmp bx,160
    jne t2_set_no
    cmp al,8
    jne t2_set_no
    jmp short t2_validate_page
t2_validate_09:
    cmp al,9
    jne t2_set_no
t2_validate_page:
    cmp t2_page,0b800h
    jne t2_set_no
    jmp short t2_query_width
t2_try_change:
    cmp enabled_flag,0''')
    return s
