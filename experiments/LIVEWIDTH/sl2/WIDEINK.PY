"""Optional native 640x200 2/4/16-ink presentation on a retained sixteen-ink GDI surface.
Apply to SAME320-staged SL/2 (never a fixed target). Share its independent
320 color and width APIs; at 640, T2WideInks distinguishes BIOS 0A formats by
the actual CRTC programming and refuses ambiguous or foreign states.
"""
from pathlib import Path
D=Path(__file__).resolve().parent
def stage(ega,start=640):
    if start not in (320,640):raise ValueError(start)
    def change(s,a,b,n=1):
        if s.count(a)!=n:raise ValueError(repr(a))
        return s.replace(a,b)
    p=ega/'TSOFT.ASM'; q=ega/'TCURSOR.ASM';z=ega/'TSOFT.DEF'
    s=p.read_text('latin1');c=q.read_text('latin1');d=z.read_text('latin1')
    if start==640:s=change(s,'t2_active dw 320\nt2_row_bytes dw 160\nt2_page dw 0b800h','t2_active dw 640\nt2_row_bytes dw 320\nt2_page dw 0a000h')
    k='    mov ax,4\n    call t2_depth_span'
    for prefix in ['flush','keep','kcols','cols']:
        a=s.index(prefix+'_row:\n');j=s.index(k,a)
        v='''    mov ax,es:[t2_proj]
    cmp ax,1
    je PREFIX_cga4
    cmp ax,2
    je PREFIX_mono
    mov ax,10
    jmp short PREFIX_pmode
PREFIX_cga4:
    mov ax,4
    jmp short PREFIX_pmode
PREFIX_mono:
    mov ax,6
PREFIX_pmode:
    call t2_depth_span'''.replace('PREFIX',prefix)
        s=s[:j]+s[j:].replace(k,v,1)
    # MASM 5 emits only short 8086 conditional jumps. Keep refusal and
    # dispatch reachable as additional format checks increase the routine.
    s=change(s,'    cmp ax,18\n    jne t2_try_change','    cmp ax,18\n    je t2_is_live_query\n    jmp t2_try_change\nt2_is_live_query:')
    k='t2_legacy_width:\n    cmp enabled_flag,0\n    je t2_set_no\n    call t2_guard\n    or ax,ax\n    jz t2_set_no'
    s=change(s,k,'''t2_legacy_width:
    cmp enabled_flag,0
    jne t2_test_board
    jmp t2_set_no
t2_test_board:
    call t2_guard
    or ax,ax
    jnz t2_has_board
    jmp t2_set_no
t2_has_board:''')
    # Only the full sixteen-color profile may satisfy the legacy 640-width
    # controller: BIOS mode 0Ah alone cannot identify a genuine extended page.
    k='    cmp t2_page,0a000h\n    jne t2_set_no\n    jmp short t2_query_width'
    s=change(s,k,'''    cmp t2_page,0a000h
    jne t2_set_no
    push si
    mov si,16
    call t2w_live
    pop si
    jc t2_set_no
    jmp short t2_query_width''')
    k='    cmp t2_proj,0\n    je t2_remembered16\n    mov ax,4'
    s=change(s,k,'''    cmp t2_proj,0
    je t2_remembered16
    cmp t2_proj,1
    je t2_remembered_cga
    mov si,2
    cmp t2_proj,2
    je t2_resume_wide
    mov si,4
t2_resume_wide:
    call t2w_program
    jnc t2_resume_native
    jmp t2_low_failed
t2_resume_native:
    jmp t2_new_mode
t2_remembered_cga:
    mov ax,4''')
    # Share the exact baseline 640×16 programmer. Do not write the shadow.
    a=s.index('    mov ax,000ah              ; T2PATCH');b=s.index('    push es\n    mov ax,0a000h',a)
    native=s[a:b].replace("t2m_pal","t2w_pal")
    s=change(s,'sEnd InitSeg',(D/'WIDEINK.INC').read_text().replace('@HIGH@',native)+'\nsEnd InitSeg')
    k='    cmp t2_proj,0\n    jne tc_twobanks\n    cmp t2_active,640'
    c=change(c,k,'''    cmp t2_proj,3
    je tc_four
    cmp t2_proj,0
    jne tc_twobanks
    cmp t2_active,640''')
    for reg,lab in [('ax','tc_leftbyte'),('bx','tc_rightbyte')]:
        k='    cmp t2_proj,0\n    je '+lab+'\n    shr '+reg+',1\n'+lab+':'
        v='''    cmp t2_proj,0
    je LAB
    shr REG,1
    cmp t2_proj,1
    je LAB
    shr REG,1
    cmp t2_proj,3
    jne LAB
    shl REG,1
'''.replace('LAB',lab).replace('REG',reg)
        if reg=='bx':v+='    inc bx                      ; full paired plane bytes\n'
        c=change(c,k,v+lab+':')
    k='    cmp t2_proj,0\n    je tc_sixteen\n    mov cx,ax'
    c=change(c,k,'''    cmp t2_proj,0
    je tc_sixteen
    cmp t2_proj,1
    je tc_cga4px
    mov cx,ax
    and cx,7
    mov bh,80h
    shr bh,cl
    shr ax,1
    shr ax,1
    shr ax,1
    cmp t2_proj,3
    jne tc_wide_px
    shl ax,1
tc_wide_px:
    jmp short tc_inkoffset
tc_cga4px:
    mov cx,ax''')
    c=change(c,'tcd_even_px:\n    shr ax,1\n    sub ax,tc_save_xbyte','tcd_even_px:\n    shr ax,1\ntc_inkoffset:\n    sub ax,tc_save_xbyte')
    k='    mov al,tc_work[di]\n    test tc_and[si],bl'
    c=change(c,k,'    call tc_ink_byte\n    cmp t2_proj,3\n    jne tc_next_ink\n    inc di\n    call tc_ink_byte\ntc_next_ink:\n    jmp tc_finish_ink\ntc_ink_byte:\n'+k)
    c=change(c,'    mov tc_work[di],al\n    inc tc_work_x','    mov tc_work[di],al\n    ret\ntc_finish_ink:\n    inc tc_work_x')
    d=change(d,' T2ModeProfile @511',' T2ModeProfile @511\n T2WideInks @512')
    for f,b in ((p,s),(q,c),(z,d)):f.write_bytes(b.replace('\n','\r\n').encode('latin1'))
if __name__=='__main__':
    import sys
    stage(Path(sys.argv[1]),int(sys.argv[2]))
