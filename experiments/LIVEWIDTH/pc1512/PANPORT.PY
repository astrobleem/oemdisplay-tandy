"""Opt-in PC1512 640x200 logical desktop through a native 320x200 viewport.
Run only against a disposable 640x200 sixteen-ink renderer staged by DEPTHWIN.
The scanout change is not a Windows GDI desktop resize.
"""
from pathlib import Path
def write(p,s):p.write_bytes(s.replace('\n','\r\n').encode('latin1'))
def once(s,a,b):
 assert s.count(a)==1,a
 return s.replace(a,b)

def stage(renderer):
    p=renderer/'EGA/TSOFT.ASM'
    s=p.read_text('latin1')
    s=once(s,'public px_width\npx_width dw 640','public px_width,px_phys,px_pan\npx_width dw 640\npx_phys dw 640\npx_pan dw 0FFFFh ; disabled or group origin 0..40')
    s=s.replace('seg px_width','seg px_phys').replace('es:[px_width]','es:[px_phys]')
    s=once(s,'    cmp px_width,320\n    jne px_keep_physical','    cmp px_pan,0FFFFh\n    je px_map_span\n    ; Pan changes the coordinate space of retention. Conservatively hide.\n    xor cx,cx\n    mov dx,80\n    jmp short px_keep_physical\npx_map_span:\n    cmp px_phys,320\n    jne px_keep_physical')
    s=once(s,' mov bp,40\n jmp short p15x_bound',''' ; BX indexes the logical shadow; project relative only when panned.
 mov bp,seg px_pan
 mov es,bp
 mov bp,es:[px_pan]
 cmp bp,0FFFFh
 je p15x_native320
 cmp bx,bp
 jae p15x_sub_origin
 push bp
 sub bp,bx
 cmp cx,bp
 ja p15x_clip_left
 pop bp
 clc
 jmp p15x_done
p15x_clip_left:
 sub cx,bp
 pop bp
 mov bx,bp
p15x_sub_origin:
 sub bx,bp
 add si,bp
p15x_native320:
 mov bp,40
 jmp short p15x_bound''')
    s=once(s,'FlushShadow endp','''FlushShadow endp

; Physical scanout only. The canonical screen DDB remains intact.
P15PanRedraw proc far
    xor ax,ax
    mov bx,200
    call FlushRows
    retf
P15PanRedraw endp''')
    s=once(s,'px_fresh:\n    call cursor_invalidate','px_fresh:\n    mov px_pan,0FFFFh\n    mov ax,px_width\n    mov px_phys,ax\n    call cursor_invalidate')
    s=once(s,'px_dis:\n    inc px_off','px_dis:\n    mov px_pan,0FFFFh\n    inc px_off')
    # Retain the legacy unsupported-layout refusal during panning, while its
    # documented physical color query continues to report the actual scanout.
    s=once(s,' cmp enabled_flag,0\n je px_depth_refuse\n mov ax,16\n cmp px_width,640',
             ' cmp enabled_flag,0\n je px_depth_refuse\n cmp px_phys,0\n je px_depth_refuse\n mov ax,16\n cmp px_phys,640')

    s=once(s,'sEnd InitSeg','''; AL=04 or 06. Check actual BIOS width/page before selecting the palette.
px_scan_mode proc near
    push ds
    push si
    push di
    mov si,ax
    xor ah,ah
    int 10h
    mov ah,0Fh
    int 10h
    mov dx,si
    cmp al,dl
    jne px_sm_bad
    or bh,bh
    jne px_sm_bad
    xor ax,ax
    mov dx,3DEh
    out dx,al
    mov dx,3DDh
    mov al,0Fh
    out dx,al
    mov dx,si
    cmp dl,6
    je px_sm_palette
    mov al,30h
px_sm_palette:
    pushf
    cli
    push ax
    mov dx,3DAh
    xor cx,cx
px_sm_vend:
    in al,dx
    test al,8
    loopnz px_sm_vend
    xor cx,cx
px_sm_vstart:
    in al,dx
    test al,8
    loopz px_sm_vstart
    pop ax
    mov dx,3D9h
    out dx,al
    popf
    clc
    jmp short px_sm_out
px_sm_bad:
    stc
px_sm_out:
    pop di
    pop si
    pop ds
    ret
px_scan_mode endp

; Private opt-in: 0 capability, 1 active flag, 2 origin in pixels,
; 3 physical width, 1000..1040 selects viewport in 8-pixel steps,
; 1100 restores full 640x200. No Enable, Disable or USER/GDI update.
cProc P15PanControl,<FAR,PUBLIC,WIN,PASCAL>,<bx,si,di,es>
    parmW operation
cBegin
    xor ax,ax
    cmp enabled_flag,1
    je px_pan_live
    jmp px_pan_exit
px_pan_live:
    cmp px_width,640
    je px_pan_native
    jmp px_pan_exit
px_pan_native:
    call px_machine
    or ax,ax
    jnz px_pan_check_mode
    jmp px_pan_exit
px_pan_check_mode:
    push ds
    mov ah,0Fh
    int 10h
    pop ds
    or bh,bh
    jz px_pan_page0
px_pan_bad_mode:
    jmp px_pan_no
px_pan_page0:
    cmp px_phys,320
    je px_pan_check4
    cmp px_phys,640
    jne px_pan_bad_mode
    cmp al,6
    jne px_pan_bad_mode
    jmp short px_pan_dispatch
px_pan_check4:
    cmp al,4
    jne px_pan_bad_mode
px_pan_dispatch:
    mov ax,operation
    or ax,ax
    jnz px_pan_nosig
    mov ax,5058h
    jmp px_pan_exit
px_pan_nosig:
    cmp ax,3
    jne px_pan_not_phys
    mov ax,px_phys
    jmp px_pan_exit
px_pan_not_phys:
    cmp ax,2
    jne px_pan_not_pos
    mov ax,px_pan
    cmp ax,0FFFFh
    jne px_pan_pixels
    jmp px_pan_exit
px_pan_pixels:
    shl ax,1
    shl ax,1
    shl ax,1
    jmp px_pan_exit
px_pan_not_pos:
    cmp ax,1
    jne px_pan_action
    xor ax,ax
    cmp px_pan,0FFFFh
    je px_pan_exit
    inc ax
    jmp short px_pan_exit
px_pan_action:
    cmp ax,1100
    je px_pan_full
    sub ax,1000
    cmp ax,40
    ja px_pan_no
    mov di,ax
    mov si,320
    jmp short px_pan_run
px_pan_full:
    mov di,0FFFFh
    mov si,640
px_pan_run:
    call cursor_hide
    cmp px_phys,si
    je px_pan_commit
    mov ax,4
    cmp si,320
    je px_pan_program
    mov ax,6
px_pan_program:
    call px_scan_mode
    jnc px_pan_commit
    ; Reconstruct the former visible raster without changing its origin.
    mov ax,4
    cmp px_phys,320
    je px_pan_restore
    mov ax,6
px_pan_restore:
    call px_scan_mode
    jc px_pan_lost
    call P15PanRedraw
    jmp short px_pan_failed
px_pan_lost:
    ; No valid scanout left. Stop all renderer flushes rather than guessing.
    mov px_phys,0
px_pan_failed:
    call cursor_show
    jmp short px_pan_no
px_pan_commit:
    mov px_pan,di
    mov px_phys,si
    call P15PanRedraw
    call cursor_show
    mov ax,1
    jmp short px_pan_exit
px_pan_no:
    xor ax,ax
px_pan_exit:
cEnd

sEnd InitSeg''')
    write(p,s)
    p=renderer/'EGA/TCURSOR.ASM'
    s=p.read_text('latin1').replace('externW px_width','externW px_phys\n    externW px_pan').replace('px_width','px_phys')
    s=once(s,'tcd_enabled:\n    cmp tc_have,0','tcd_enabled:\n    cmp px_phys,0\n    jne tcd_screen\n    ret\ntcd_screen:\n    cmp tc_have,0')
    s=once(s,'    sub ax,tc_hot_x\n    mov tc_origin_x,ax','''    sub ax,tc_hot_x
    cmp px_pan,0FFFFh
    je tcr_store_x
    mov dx,px_pan
    shl dx,1
    shl dx,1
    shl dx,1
    sub ax,dx
tcr_store_x:
    mov tc_origin_x,ax''')
    write(p,s)
    p=renderer/'EGA/TSOFT.DEF'
    write(p,once(p.read_text(),' P15XControl @510',' P15XControl @510\n P15PanControl @513'))

if __name__ == "__main__":
    import argparse
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("renderer", type=Path)
    stage(p.parse_args().renderer)
