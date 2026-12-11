; Task-time capability prerequisite, not a memory or mode change.
; Returns 1800h only for the active PCjr pan profile with safe DOS ownership
; and exact BIOS both-side page encoding. Zero leaves the request refused.
jr_pan_ready proc far
    cmp enabled_flag,0
    je jrpan_not_ready
    cmp video_seg,1800h
    jne jrpan_not_ready
    call jr_guard
    or ax,ax
    jz jrpan_not_ready
    mov ax,320
    call jr_page
    retf
jrpan_not_ready:
    xor ax,ax
    retf
jr_pan_ready endp

cProc JrPanReady,<FAR,PUBLIC,WIN,PASCAL>
cBegin
    call jr_pan_ready
cEnd
