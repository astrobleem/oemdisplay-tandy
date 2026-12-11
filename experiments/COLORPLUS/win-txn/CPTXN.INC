; Private fixture-only endpoint. The lab Win16 shell owns all DC contexts.
; The physical timing and both backing bands never change.
cProc CpCommitShape,<FAR,PUBLIC,WIN,PASCAL>,<bx,cx,dx,si,di,es>
    parmW width
    parmW height
    parmW leftpx
    parmW toppx
    localW beforeW
    localW beforeH
    localW xBefore
    localW yBefore
cBegin
    xor ax,ax
    cmp width,320
    jne cpc_full
    cmp height,200
    cp_need je,cpc_end
    cmp leftpx,0
    cp_need je,cpc_end
    cmp toppx,0
    cp_need je,cpc_end
    jmp short cpc_pre
cpc_full:
    cmp width,640
    cp_need je,cpc_end
    cmp height,400
    cp_need je,cpc_end
    cmp leftpx,320
    cp_need jbe,cpc_end
    test leftpx,7
    cp_need jz,cpc_end
    cmp toppx,200
    cp_need jbe,cpc_end
    test toppx,3
    cp_need jz,cpc_end
cpc_pre:
    mov ax,1
    push ax
    call CpViewportGate
    cmp ax,7
    jne cpc_fail
    cmp xy_copy_mode,0
    jne cpc_fail
    cmp hp_enabled,0
    jne cpc_fail
    mov ax,cp_boot_w
    mov beforeW,ax
    mov ax,cp_boot_h
    mov beforeH,ax
    mov ax,hp_left
    mov xBefore,ax
    mov ax,hp_top
    mov yBefore,ax
    mov ax,width
    mov bx,height
    call cpc_latch
    mov ax,leftpx
    mov dx,toppx
    call hp_set
    mov ax,1
    push ax
    call CpViewportGate
    cmp ax,7
    jne cpc_restore
    mov dx,hp_left
    cmp dx,leftpx
    jne cpc_restore
    mov dx,hp_top
    cmp dx,toppx
    jne cpc_restore
    jmp short cpc_end
cpc_restore:
    mov ax,beforeW
    mov bx,beforeH
    call cpc_latch
    mov ax,xBefore
    mov dx,yBefore
    call hp_set
cpc_fail:
    xor ax,ax
cpc_end:
cEnd

cpc_latch proc near
    mov cp_boot_w,ax
    mov cp_boot_h,bx
    mov shadow_device.bmWidth,ax
    mov shadow_device.bmHeight,bx
    ret
cpc_latch endp
