; PCjr-only hardware preflight. Does not change any mode or memory.
; DS is the driver's data segment. AX=1 if the 32KB span is reserved;
; AX=0 otherwise. The policy is the same as the DOS JRGUARD launcher.
externFP GetWinFlags
jr_guard proc far
    push bx
    push cx
    push dx
    push si
    push es
    call GetWinFlags
    test ax,0001h              ; WF_PMODE from Win 3.0 DDK
    jnz jr_no
    mov ax,0f000h
    mov es,ax
    cmp byte ptr es:[0fffeh],0fdh
    jne jr_no
    mov ah,30h
    int 21h
    cmp al,3
    jb jr_no
    mov ah,52h
    int 21h
    cmp bx,2
    jb jr_no
    mov ax,es:[bx-2]
    mov dx,4096
jr_walk:
    cmp ax,50h
    jb jr_no
    cmp ax,0a000h
    jae jr_no
    mov es,ax
    mov bl,es:[0]
    cmp bl,'M'
    je jr_mcb
    cmp bl,'Z'
    jne jr_no
jr_mcb:
    mov si,ax
    inc si
    mov cx,es:[3]
    add cx,si
    jc jr_no
    cmp cx,0a000h
    ja jr_no
    cmp si,1800h
    ja jr_next
    cmp cx,2000h
    jb jr_next
    cmp word ptr es:[1],8
    jne jr_no
    jmp short jr_yes
jr_next:
    cmp bl,'Z'
    je jr_last
    mov ax,cx
    dec dx
    jnz jr_walk
    jmp short jr_no
jr_last:
    cmp cx,1800h
    ja jr_no
jr_yes:
    mov ax,1
    jmp short jr_guard_done
jr_no:
    xor ax,ax
jr_guard_done:
    pop es
    pop si
    pop dx
    pop cx
    pop bx
    ret
jr_guard endp

; AX=desired width on entry; AX=validated physical video segment or zero.
; Check both the CPU and CRTC page in the BDA; never fall back to B800h.
jr_page proc far
    push bx
    push dx
    push es
    mov dx,40h
    mov es,dx
    cmp ax,160
    je jr_page_narrow
    cmp ax,320
    jne jr_page_bad
    mov bx,1800h
    mov dx,3609h
    jmp short jr_page_compare
jr_page_narrow:
    mov bx,1c00h
    mov dx,3f08h
jr_page_compare:
    cmp es:[49h],dl
    jne jr_page_bad
    mov al,es:[8ah]
    and al,3fh
    cmp al,dh
    jne jr_page_bad
    mov ax,bx
    jmp short jr_page_done
jr_page_bad:
    xor ax,ax
jr_page_done:
    pop es
    pop dx
    pop bx
    ret
jr_page endp
