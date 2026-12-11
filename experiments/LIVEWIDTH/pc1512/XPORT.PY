"""Opt-in Windows 3.0 real-mode PC1512 four-ink native 320/640 profile.
Use stage() on disposable BUILD88 640x200x4 and 320x200x4 source trees.
The latter supplies the existing black/cyan/magenta/white palette; both
hardware modes keep the 640-wide four-plane DDK storage/PDEVICE stride.
Do not overlay the existing independent desktop with sixteen logical colours.
"""
from pathlib import Path
D=Path(__file__).resolve().parent
def once(s,a,b,n=1):
    if s.count(a)!=n:raise ValueError((a[:75],s.count(a)))
    return s.replace(a,b)
def save(p,s):p.write_bytes(s.replace('\n','\r\n').encode('latin1'))
def patch(renderer,start):
    if start not in (320,640):raise ValueError(start)
    e=renderer/'EGA'; pa=e/'TSOFT.ASM'; s=pa.read_text('latin1');cu=e/'TCURSOR.ASM';c=cu.read_text('latin1')
    if 'dw -1,20,0,0,4,size BITMAP' not in s or '    dd 000ffff00h' not in s.lower().replace('    DD','    dd'):raise ValueError('requires four-colour CGA CM shared tables')
    s=once(s,'enabled_flag db 0',f'public px_width\npx_width dw {start}\npx_inq dw 0\npx_on dw 0\npx_off dw 0\npx_first dw 4 dup(0)\nenabled_flag db 0')
    for name in ('flush','keep','kcols','cols'):
        a=s.index('\n'+name+'_row:\n')+len(name)+7;b=s.index(name+'_next_row:\n',a)
        if 'p15_row' not in s[a:b]:raise ValueError(name)
        row='bp' if name in ('flush','keep') else 'ss:[bp-2]'
        bx='xor bx,bx\n    mov cx,80' if name in ('flush','keep') else 'mov bx,ss:[bp-6]\n    mov cx,ss:[bp-8]'
        s=s[:a]+f'''    mov dx,{row}
    mov ax,320
    mul dx
    mov si,ax
    mov dx,{row}
    mov ax,seg px_width
    mov es,ax
    mov ax,es:[px_width]
    {bx}
    call p15_xspan
'''+s[b:]
    s=once(s,'FlushColumns endp\n','FlushColumns endp\n'+(D/'P15XSPAN.INC').read_text()+'\n')
    s=once(s,'    ; P15PATCH: logical bytes are physical bytes','''    cmp px_width,320
    jne px_keep_physical
    shl cx,1                    ; packed mode: two bytes per eight pixels
    shl dx,1
px_keep_physical:''')
    s=once(s,'    mov ax,size GDIINFO\n    jmp enable_done','''    les di,device
    mov ax,px_width
    mov es:[di+8],ax
    mov es:[di].dpMLoVpt,ax
    mov es:[di].dpMHiVpt,ax
    inc px_inq
    cmp px_inq,1
    jne px_after_inq
    mov ax,[bp+2]
    mov px_first[0],ax
    mov ax,[bp+4]
    mov px_first[2],ax
    mov px_first[4],di
    mov ax,es
    mov px_first[6],ax
px_after_inq:
    mov ax,size GDIINFO
    jmp enable_done''')
    s=once(s,'enable_device:\n    push ds','''enable_device:
    call px_machine
    or ax,ax
    jnz px_known
    jmp enable_done
px_known:
    les di,device
    cld
    push ds''')
    a=s.index('    mov si,offset physical_device');b=s.index('    pop ds\n',a)+len('    pop ds\n')
    s=s[:b]+'''    les di,device
    mov ax,px_width
    mov es:[di].bmWidth,ax
    mov shadow_device.bmWidth,ax
'''+s[b:]
    s=once(s,"    jne enable_ok\n    call cursor_invalidate","    je px_fresh\n    jmp enable_ok\npx_fresh:\n    call cursor_invalidate")
    k='    mov ax,6                  ; P15PATCH: ROS mode 6, CGA 640x200'
    s=once(s,k,'''    cmp al,3
    jne px_failed
    or bh,bh
    jne px_failed
    cmp px_width,320
    jne px_native_high
    mov ax,4
    int 10h
    mov ah,0fh
    int 10h
    cmp al,4
    jne px_restore
    or bh,bh
    jne px_restore
    mov dx,3d9h
    mov al,30h
    out dx,al
    jmp px_shadow
px_restore:
    mov ax,3
    int 10h
px_failed:
    mov ax,ScratchSel
    or ax,ax
    jz px_fail_done
    cCall FreeSelector,<ax>
    mov ScratchSel,0
px_fail_done:
    xor ax,ax
    jmp enable_done
px_native_high:
'''+k)
    k='    ; seasip.info: with interrupts off'
    s=once(s,k,'''    mov ah,0fh
    int 10h
    cmp al,6
    jne px_restore
    or bh,bh
    jne px_restore
'''+k)
    k='    pop es\n    mov ax,seg shadow_bits\n    mov es,ax\n    xor di,di\n    xor ax,ax\n    mov cx,32000'
    s=once(s,k,k.replace('    pop es\n','    pop es\npx_shadow:\n'))
    s=once(s,'    mov enabled_flag,1','    inc px_on\n    mov enabled_flag,1')
    s=once(s,'    mov word ptr diag_markers+2,2222h','''    cmp enabled_flag,0
    jne px_dis
    jmp disable_done
px_dis:
    inc px_off
    mov word ptr diag_markers+2,2222h''')
    s=once(s,'sEnd InitSeg',(D/'XQUERY.INC').read_text()+'\nsEnd InitSeg')
    c=once(c,'    externB enabled_flag','    externB enabled_flag\n    externW px_width')
    c=once(c,'    cmp tc_right,640\n    jle tcd_right\n    mov tc_right,640','    mov ax,px_width\n    cmp tc_right,ax\n    jle tcd_right\n    mov tc_right,ax')
    c=once(c,'    shr ax,1\n    mov tc_save_xbyte,ax','    cmp px_width,320\n    je px_cur_left\n    shr ax,1\npx_cur_left:\n    mov tc_save_xbyte,ax')
    c=once(c,'    shr bx,1\n    sub bx,ax','    cmp px_width,320\n    je px_cur_right\n    shr bx,1\npx_cur_right:\n    sub bx,ax')
    for tag,reg in (('tcg','3deh'),('tcp','3ddh')):
        k=f'{tag}_plane:\n    mov dx,{reg}'
        c=once(c,k,f'{tag}_plane:\n    cmp px_width,320\n    je px_{tag}_row\n    mov dx,{reg}')
        c=once(c,f'    out dx,al\n    push bx\n    mov bx,tc_save_y\n    mov bp,tc_save_rows\n{tag}_row:',f'    out dx,al\npx_{tag}_row:\n    push bx\n    mov bx,tc_save_y\n    mov bp,tc_save_rows\n{tag}_row:')
        before='    inc bl' if tag=='tcg' else '    shl bl,1'
        k=f'    jnz {tag}_row\n    pop bx\n'+before
        c=once(c,k,f'    jnz {tag}_row\n    pop bx\n    cmp px_width,320\n    jne px_{tag}_more\n    ret\npx_{tag}_more:\n'+before)
    c=once(c,'    shl cx,1\n    shl cx,1\n    cld\n    rep movsb','    cmp px_width,320\n    je px_cur_copysize\n    shl cx,1\n    shl cx,1\npx_cur_copysize:\n    cld\n    rep movsb')
    k='    mov ax,tc_work_x\n    mov cx,ax\n    and cx,7\n    mov bh,80h'
    c=once(c,k,'''    mov ax,tc_work_x
    mov cx,ax
    cmp px_width,320
    jne px_cur_bit
    and cx,3
    xor cx,3
    shl cx,1
    mov bh,3
    shl bh,cl
    shr ax,1
    shr ax,1
    jmp short px_cur_offset
px_cur_bit:
    and cx,7
    mov bh,80h''')
    c=once(c,'    shr ax,1\n    sub ax,tc_save_xbyte','    shr ax,1\npx_cur_offset:\n    sub ax,tc_save_xbyte')
    for n in ('and','xor'):
        k=f'    mov cx,4\ntcd_{n}_plane:';c=once(c,k,f'    mov cx,1\n    cmp px_width,320\n    je tcd_{n}_plane\n    mov cx,4\ntcd_{n}_plane:')
    # A native-16 planar bitwise complement is NOT the same as XOR of
    # the four logical indices. G=idx0 and R=idx1 after AND/XOR;
    # rebuild B and I from G|R so cyan inverts to magenta in both modes.
    c=once(c,'    mov di,ax\n    test tc_and[si],bl','    mov di,ax\n    push di\n    test tc_and[si],bl')
    c=once(c,'tcd_xor_done:\n    inc tc_work_x','''tcd_xor_done:
    pop di
    cmp px_width,640
    jne px_composited
    mov si,di
    add si,tc_plane_size
    mov al,tc_work[si]
    add si,tc_plane_size
    or al,tc_work[si]
    and al,bh
    mov dl,bh
    not dl
    and tc_work[di],dl
    or tc_work[di],al
    add si,tc_plane_size
    and tc_work[si],dl
    or tc_work[si],al
px_composited:
    inc tc_work_x''')
    # The maximum packed footprint is (32 rows * 9 bytes); no high-plane
    # writes in this mode, so the existing 640-byte arrays are sufficient.
    c=once(c,'    cmp ax,160                ; P15PATCH: per plane','    cmp px_width,320\n    jne px_cap_plane\n    cmp ax,288\n    jmp short px_cap_cmp\npx_cap_plane:\n    cmp ax,160\npx_cap_cmp:')
    dp=e/'TSOFT.DEF';de=once(dp.read_text('latin1'),' UserRepaintDisable @500\n',' UserRepaintDisable @500\n P15XControl @510\n')
    rp=renderer/'SDIB88.ASM';r=once(rp.read_text('latin1'),'extrn enabled_flag:BYTE','extrn enabled_flag:BYTE\nextrn px_width:WORD')
    r=once(r,'cmp bx,640\n    jle sd_clip_right\n    mov bx,640','cmp bx,px_width\n    jle sd_clip_right\n    mov bx,px_width')
    for p,v in ((pa,s),(cu,c),(dp,de),(rp,r)):save(p,v)


def stage(renderer,low,adapter_source,start=320):
    """Prepare both source surfaces; compile all renderer objects after this call."""
    import shutil
    from importlib.machinery import SourceFileLoader
    m=SourceFileLoader("pc1512base",str(adapter_source)).load_module()
    for f in m.MODECOL_FILES:shutil.copyfile(low/f,renderer/f)
    asm=renderer/"EGA/TSOFT.ASM"
    h=asm.read_text("latin1");l=(low/"EGA/TSOFT.ASM").read_text("latin1")
    for a,z in m.TSOFT_SECTIONS:
        h=once(h,m._span(h,a,z),m._span(l,a,z))
    save(asm,h)
    m.patch_staged(renderer/"EGA")
    h=once(asm.read_text("latin1"),"dw -1,80,0,0,16,size BITMAP","dw -1,20,0,0,4,size BITMAP")
    save(asm,h);patch(renderer,start)

if __name__=="__main__":
    import argparse
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("renderer",type=Path)
    p.add_argument("low",type=Path)
    p.add_argument("adapter_source",type=Path)
    p.add_argument("--start",type=int,choices=(320,640),default=320)
    a=p.parse_args();stage(a.renderer,a.low,a.adapter_source,a.start)
