externFP GetWinFlags
px_machine proc near
 push es
 push ds
 push si
 push di
 push cx
 call GetWinFlags
 test ax,1
 jnz px_m_no
 mov ax,0fc00h
 mov es,ax
 push cs
 pop ds
 cld
 mov si,offset px_id1
 mov di,16h
 mov cx,7
 repe cmpsb
 jne px_m_no
 mov si,offset px_id2
 mov di,22ceh
 mov cx,11
 repe cmpsb
 jne px_m_no
 mov ax,1
 jmp short px_m_done
px_m_no:
 xor ax,ax
px_m_done:
 pop cx
 pop di
 pop si
 pop ds
 pop es
 ret
px_machine endp
px_id1 db 'Amstrad'
px_id2 db 'AMSTRAD PC '
cProc P15XControl,<FAR,PUBLIC,WIN,PASCAL>,<bx,es>
 parmW request
cBegin
 mov ax,request
 or ax,ax
 jnz px_nonzero
 jmp px_width_query
px_nonzero:
 cmp ax,19
 jne px_not_id
 mov ax,5034h
 jmp px_end
px_not_id:
 cmp ax,1
 jne px_not_n
 mov ax,px_inq
 jmp px_end
px_not_n:
 cmp ax,2
 jne px_not_on
 mov ax,px_on
 jmp px_end
px_not_on:
 cmp ax,3
 jne px_not_off
 mov ax,px_off
 jmp px_end
px_not_off:
 cmp ax,10
 jb px_other
 cmp ax,13
 ja px_other
 sub ax,10
 shl ax,1
 mov bx,ax
 mov ax,px_first[bx]
 jmp px_end
px_other:
 cmp ax,18
 je px_active
 cmp ax,320
 je px_ask
 cmp ax,640
 jne px_no
px_ask:
 cmp enabled_flag,0
 jne px_no
 mov px_width,ax
 jmp px_end
px_active:
 cmp enabled_flag,0
 je px_no
 call px_machine
 or ax,ax
 jz px_no
 mov ax,40h
 mov es,ax
 mov al,es:[49h]
 cmp px_width,640
 jne px_low
 cmp al,6
 jne px_no
 jmp short px_width_query
px_low:
 cmp al,4
 jne px_no
px_width_query:
 mov ax,px_width
 jmp px_end
px_no:
 xor ax,ax
px_end:
cEnd
