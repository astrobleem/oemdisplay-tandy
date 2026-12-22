"""Bounded lit edge panning for the single-page Tandy HPXY build."""

CLAMP = """    or ax,ax
    jns xys_x0
    xor ax,ax
xys_x0:
    cmp ax,320
    jle xys_x1
    mov ax,320
xys_x1:
    and ax,0fff8h
    or dx,dx
    jns xys_y0
    xor dx,dx
xys_y0:
    cmp dx,56
    jle xys_y1
    mov dx,56
xys_y1:
    and dx,0fffch
"""

WRAPPER = """; Large requests retain the guarded full repaint. Short requests move
; one axis at a time. An X8 move can change only the old 8-pixel edge
; opposite the direction of movement; the next viewport is fully packed
; before changing the CRTC on retrace. No beam-timing assumption.
public hp_set
hp_set proc far
    push bx
    push cx
    push dx
    push si
    push di
    push bp
    push ds
    push es
    mov bx,seg hp_left
    mov ds,bx
""" + CLAMP + """    mov si,ax
    mov di,dx
    cmp enabled_flag,0
    je hpw_direct
    cmp hp_enabled,0
    je hpw_direct
    mov cx,ax
    sub cx,hp_left
    jns hpw_absx
    neg cx
hpw_absx:
    cmp cx,64
    ja hpw_direct
    mov cx,dx
    sub cx,hp_top
    jns hpw_absy
    neg cx
hpw_absy:
    cmp cx,16
    ja hpw_direct
    cmp ax,hp_left
    jne hpw_hold
    cmp dx,hp_top
    je hpw_done
hpw_hold:
    call cursor_hide
hpw_next:
    mov ax,hp_left
    mov dx,hp_top
    cmp dx,di
    jb hpw_down
    ja hpw_up
    cmp ax,si
    jb hpw_right
    ja hpw_left
    jmp short hpw_show
hpw_down:
    add dx,4
    jmp short hpw_step
hpw_up:
    sub dx,4
    jmp short hpw_step
hpw_right:
    add ax,8
    jmp short hpw_step
hpw_left:
    sub ax,8
hpw_step:
    call hp_step
    cmp hp_enabled,0
    jne hpw_next
    ; A failed retrace disables the hardware shift. Complete at the
    ; target under the original guarded path; don't continue stepping.
    mov ax,si
    mov dx,di
    call hp_step
hpw_show:
    call cursor_show
    jmp short hpw_done
hpw_direct:
    call hp_step
hpw_done:
    mov ax,hp_left
    pop es
    pop ds
    pop bp
    pop di
    pop si
    pop dx
    pop cx
    pop bx
    retf
hp_set endp
"""

OLD_STEP = """public hp_set
hp_set proc far
    push bx
    push cx
    push dx
    push si
    push di
    push bp
    push ds
    push es
    mov bx,seg hp_left
    mov ds,bx
""" + CLAMP

STEP = """; AX,DX already clamped by hp_set; DS is the driver's data segment.
hp_step proc near
    push bx
    push cx
    push dx
    push si
    push di
    push bp
    push es
"""

OLD_GATE = """    ; A pure Y4 step occupies 160 of each bank's 192 offscreen bytes.
    ; Every staged destination is outside the OLD visible view, both ways.
    cmp hp_delta,0
    jne xys_blank_strip
    cmp hp_dy,4
    je xys_commit_start
    cmp hp_dy,-4
    je xys_commit_start
xys_blank_strip:
    call hp_blank
xys_commit_start:
"""

OLD_RESUME = """    jmp short xys_present
xys_stage_bad:"""

NEW_RESUME = """    mov ax,hp_start
    call hp_present
    jc xys_recover
    inc hp_hardware
    jmp short xys_show
xys_stage_bad:"""


def once(text, before, after):
    if text.count(before) != 1:
        raise ValueError(f"Unexpected HPXY pan source near {before!r}")
    return text.replace(before, after)


def transform(raw):
    text = raw.decode("latin1").replace("\r\n", "\n")
    text = once(text, OLD_STEP, STEP)
    text = once(text, OLD_GATE, "")
    text = once(text, OLD_RESUME, NEW_RESUME)
    text = once(text, "    ; The Y4 fast path has not blanked yet. Recovery must own blanking.",
                "xys_recover:\n    ; A failed retrace owns its own guarded recovery.")
    text = once(text, """    pop es
    pop ds
    pop bp
    pop di
    pop si
    pop dx
    pop cx
    pop bx
    retf
hp_set endp
""", """    pop es
    pop bp
    pop di
    pop si
    pop dx
    pop cx
    pop bx
    ret
hp_step endp
""" + WRAPPER)
    return text.replace("\n", "\r\n").encode("latin1")
