"""Opt-in horizontal viewport for the SL/2 Video II six-format renderer.

Run after WIDEINK on a disposable stage. The logical 640x200x16 surface
remains 64,000 bytes. Mode 09 uses four B800 banks, *not* the A000 linear
scanout, and the origin must be applied to screen spans and cursor alike.
"""
from pathlib import Path

def stage(ega):
    def once(s,a,b):
        if s.count(a)!=1:raise ValueError('Unexpected SL/2 source: '+repr(a))
        return s.replace(a,b)
    p=ega/'TSOFT.ASM'; q=ega/'TCURSOR.ASM'; d=ega/'TSOFT.DEF'
    s=p.read_text('latin1'); c=q.read_text('latin1'); z=d.read_text('latin1')
    s=once(s,'public t2_proj\nt2_proj dw 0','public t2_proj,t2_pan\nt2_pan dw 0ffffh\nt2_proj dw 0')
    if s.count('    call t2_span\n')!=4:raise ValueError('Expected four guarded 16-ink span callers')
    s=once(s,'    mov bp,80\n    cmp ax,640\n    je t2sp_width','''    ; ES = driver data, DS = planar shadow. Trim in logical group
    ; coordinates first, then let the ordinary 320 writer clip right.
    mov bp,es:[t2_pan]
    cmp bp,0ffffh
    je t2sp_full
    cmp ax,640
    t2_span_guard je,t2sp_bad
    cmp bp,40
    t2_span_guard jbe,t2sp_bad
    cmp si,bp
    jae t2sp_map
    sub bp,si
    cmp bx,bp
    t2_span_guard ja,t2sp_ok
    sub bx,bp
    mov si,es:[t2_pan]
t2sp_map:
    sub si,es:[t2_pan]
    cmp si,40
    t2_span_guard jb,t2sp_ok
    mov ax,320
t2sp_full:
    mov bp,80
    cmp ax,640
    je t2sp_width''')
    s=once(s,'    add si,ax\n    pop dx\n    cmp bp,640','''    add si,ax
    pop dx
    ; DI is physical; read SI from the original logical 80-group plane.
    cmp word ptr es:[t2_pan],0ffffh
    je t2sp_coords
    add si,es:[t2_pan]
t2sp_coords:
    cmp bp,640''')
    s=once(s,'    inc t2_off\n    pushf\n    cli\n    mov enabled_flag,0','''    inc t2_off
    pushf
    cli
    mov enabled_flag,0
    cmp t2_pan,0ffffh
    je t2vp_disabled
    mov t2_pan,0ffffh
    mov t2_row_bytes,320
    mov t2_page,0a000h
t2vp_disabled:''')
    s=once(s,'sEnd InitSeg',Path(__file__).with_name('T2PAN.INC').read_text('latin1')+'\nsEnd InitSeg')
    c=once(c,'    externW t2_page','    externW t2_pan\n    externW t2_page')
    c=once(c,'    cmp t2_proj,3\n    je tc_four','    cmp t2_pan,0ffffh\n    jne tc_four\n    cmp t2_proj,3\n    je tc_four')
    c=once(c,'    mov ax,t2_active\n    cmp tc_right,ax','''    mov ax,t2_active
    cmp t2_pan,0ffffh
    je tcd_phys
    mov ax,320
tcd_phys:
    cmp tc_right,ax''')
    c=once(c,'    sub ax,tc_hot_x\n    mov tc_origin_x,ax','''    sub ax,tc_hot_x
    cmp t2_pan,0ffffh
    je tcr_vpx
    push dx
    mov dx,t2_pan
    shl dx,1
    shl dx,1
    shl dx,1
    sub ax,dx
    pop dx
tcr_vpx:
    mov tc_origin_x,ax''')
    c=once(c,'    cmp t2_proj,0\n    ck_require je,ckb_legacy','''    ; Retention geometry is logical. Use the full hide/restore path
    ; when the visible coordinates are relative to a 320-pixel crop.
    cmp t2_pan,0ffffh
    ck_require je,ckb_legacy
    cmp t2_proj,0
    ck_require je,ckb_legacy''')
    z=once(z,' T2WideInks @512',' T2WideInks @512\n T2PanControl @513')
    z=once(z,'Tandy 640x200 4-color software raster','Video II live 640x200x16 + 320 viewport')
    for f,t in [(p,s),(q,c),(d,z)]: f.write_bytes(t.replace('\n','\r\n').encode('latin1'))

if __name__=='__main__':
    import sys
    stage(Path(sys.argv[1]))
