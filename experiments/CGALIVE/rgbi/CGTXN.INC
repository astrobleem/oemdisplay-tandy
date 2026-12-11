; Sole-task fixture only. No public menu or arbitrary application support.
; Keep the same CGA text raster, pitch and backing. Only these two profiles.
cProc CgFixtureShape,<FAR,PUBLIC,WIN,PASCAL>,<bx,cx,dx,si,di,es>
    parmW width
    parmW height
    parmW leftpx
    parmW toppx
    localW beforeW
    localW xBefore
    localW yBefore
cBegin
    xor ax,ax
    cmp width,VIEW_COLS
    jne cgf_full
    cmp height,VIEW_ROWS
    cg_need je,cgf_exit
    cmp leftpx,0
    cg_need je,cgf_exit
    cmp toppx,0
    cg_need je,cgf_exit
    jmp short cgf_pre
cgf_full:
    cmp width,SCREEN_WIDTH
    cg_need je,cgf_exit
    cmp height,SCREEN_HEIGHT
    cg_need je,cgf_exit
    cmp leftpx,SCREEN_WIDTH-VIEW_COLS
    cg_need jbe,cgf_exit
    test leftpx,7
    cg_need jz,cgf_exit
    cmp toppx,SCREEN_HEIGHT-VIEW_ROWS
    cg_need jbe,cgf_exit
cgf_pre:
    mov ax,1
    push ax
    call CgViewProbe
    or ax,ax
    cg_need jnz,cgf_exit
    mov beforeW,ax
    mov ax,pan_x
    mov xBefore,ax
    mov ax,pan_top
    mov yBefore,ax
    mov ax,width
    call cg_shape
    mov ax,leftpx
    mov dx,toppx
    call pan_set
    call cg_check
    jc cgf_restore
    mov ax,pan_x
    cmp ax,leftpx
    jne cgf_restore
    mov ax,pan_top
    cmp ax,toppx
    jne cgf_restore
    mov ax,cg_width
    cmp ax,width
    jne cgf_restore
    mov ax,cg_height
    cmp ax,height
    jne cgf_restore
    mov ax,1
    jmp short cgf_exit
cgf_restore:
    mov ax,beforeW
    call cg_shape
    mov ax,xBefore
    mov dx,yBefore
    call pan_set
    xor ax,ax
cgf_exit:
cEnd
