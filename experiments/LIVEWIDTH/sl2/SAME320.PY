"""Opt-in T2ModeProfile API: 320x200 physical sixteen/four; GDI always sixteen.
Apply to the private 320-pixel tri-width staging directory, not a fixed build.
These are same-geometry presentation changes: never disable GDI, edit USER
structures or allocate/discard a shadow. A separate entry reports the observed
native BIOS profile and only permits a physical switch at the matching width.
"""
from pathlib import Path
import sys
BASE=Path(__file__).resolve().parent
def stage(ega):
    def change(s,a,b,n=1):
        if s.count(a)!=n:raise ValueError(repr(a))
        return s.replace(a,b)
    p=ega/'TSOFT.ASM';q=ega/'TCURSOR.ASM';z=ega/'TSOFT.DEF'
    s=p.read_text('latin1');c=q.read_text('latin1');d=z.read_text('latin1')
    s=change(s,'t2_active dw 320','public t2_proj\nt2_proj dw 0\nt2_tx db 0\nt2_active dw 320')
    k='    call t2_span\n'
    for head in ('flush','keep','kcols','cols'):
        begin=s.index('\n'+head+'_row:\n')
        j=s.index(k,begin)
        block='''    cmp word ptr es:[t2_proj],0
    je PREFIX_fullink
    push si
    push dx
    mov cx,bx
    mov bx,si
    mov ax,320
    mul dx
    mov si,ax
    pop dx
    mov ax,4
    call t2_depth_span
    pop si
    jmp PREFIX_next_row
PREFIX_fullink:
'''.replace('PREFIX',head)
        s=s[:j]+block+s[j:]
    s=change(s,'t2_span endp\n','t2_span endp\n'+(BASE/'T2DEPTH.INC').read_text()+(BASE.parent/'pc1512/PROJECT.INC').read_text())
    s=change(s,'FlushShadow endp\n','''FlushShadow endp
t2_repaint_all proc far
    call FlushShadow
    retf
t2_repaint_all endp
''')
    # Task switching may disable/re-enable DISPLAY independently of the panel.
    # Re-acquire the selected native 320/4 state before accepting the device.
    s=change(s,'    mov old_mode,al\n    cmp t2_active,320','''    mov old_mode,al
    cmp t2_proj,0
    je t2_remembered16
    mov ax,4
    int 10h
    mov ah,0fh
    int 10h
    cmp al,4
    jne t2_resume_fail
    or bh,bh
    jnz t2_resume_fail
    mov ax,0b00h
    mov bx,0010h
    int 10h
    mov ax,0b00h
    mov bx,0101h
    int 10h
    jmp t2_new_mode
t2_resume_fail:
    jmp t2_low_failed
t2_remembered16:
    cmp t2_active,320''')
    needle='    cmp enabled_flag,0\n    je t2_set_no\n    call t2_guard'
    s=change(s,needle,'    cmp t2_proj,0\n    je t2_legacy_width\n    jmp t2_set_no\nt2_legacy_width:\n'+needle)
    s=change(s,'t2_publish:\n','t2_publish:\n    mov t2_proj,0\n')
    s=change(s,'sEnd InitSeg',(BASE/'SAME320.INC').read_text()+'\nsEnd InitSeg')
    c=change(c,'    externW t2_active','    externW t2_proj\n    externW t2_active')
    c=change(c,'    cmp t2_active,640\n    jne tc_bank','    cmp t2_proj,0\n    jne tc_twobanks\n    cmp t2_active,640\n    jne tc_bank')
    c=change(c,'    jne tc_four\n    mov bx,ax','    jne tc_four\ntc_twobanks:\n    mov bx,ax')
    c=change(c,'    mov ax,tc_left\n    shr ax,1\n    mov tc_save_xbyte,ax','''    mov ax,tc_left
    shr ax,1
    cmp t2_proj,0
    je tc_leftbyte
    shr ax,1
tc_leftbyte:
    mov tc_save_xbyte,ax''')
    c=change(c,'    dec bx\n    shr bx,1\n    sub bx,ax','''    dec bx
    shr bx,1
    cmp t2_proj,0
    je tc_rightbyte
    shr bx,1
tc_rightbyte:
    sub bx,ax''')
    c=change(c,'    mov ax,tc_work_x\n    mov bh,0f0h','''    mov ax,tc_work_x
    cmp t2_proj,0
    je tc_sixteen
    mov cx,ax
    and cx,3
    shl cx,1
    mov bh,0c0h
    shr bh,cl
    shr ax,1
    jmp short tcd_even_px
tc_sixteen:
    mov bh,0f0h''')
    # Legacy retained-column geometry is in nibble units: force the safe
    # hide/flush/show path rather than mis-comparing it with packed bytes.
    c=change(c,'    ck_require jne,ckb_legacy\n    cmp tc_busy,0','    ck_require jne,ckb_legacy\n    cmp t2_proj,0\n    ck_require je,ckb_legacy\n    cmp tc_busy,0')
    d=change(d,' T2ModeWidth @510',' T2ModeWidth @510\n T2ModeProfile @511')
    for f,b in ((p,s),(q,c),(z,d)):f.write_bytes(b.replace('\n','\r\n').encode('latin1'))
if __name__=='__main__':stage(Path(sys.argv[1]))
