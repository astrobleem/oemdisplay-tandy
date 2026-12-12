.8086
_TEXT segment word public 'CODE'
assume cs:_TEXT
public _eh_win_call,_eh_win_stack
; Near C, internal only: far input/count/extent/ink/scratch segment.
_eh_win_call proc near
    push bp
    mov bp,sp
    push ds
    push es
    push si
    lds si,[bp+4]
    mov cx,[bp+8]
    mov dx,[bp+10]
    mov ax,[bp+12]
    mov es,[bp+14]
    call eh_fixed_multi
    mov ax,0
    adc ax,0
    pop si
    pop es
    pop ds
    pop bp
    ret
_eh_win_call endp
; Doubleword result DX:AX = SS:SP at this call.
_eh_win_stack proc near
    mov dx,ss
    mov ax,sp
    ret
_eh_win_stack endp
include EHSCAN.INC
include EHSOLID.INC
include EHMULTI.INC
_TEXT ends
end
