"""Opt-in SL/2 .DRV staging hook; call AFTER the fixed T2PATCH and text port.
No shipped build calls this. Initial width selects the diagnostic boot case.
A controlled Windows client may change width ONLY while DISPLAY is disabled.
The panel still must verify USER/GDI, repaint, handle input, and roll back.
"""
from pathlib import Path
import sys
D=Path(__file__).resolve().parent
def sub(src,a,b,n=1):
    if src.count(a)!=n:
        raise ValueError(f'expected {n} instances of {a[:80]!r}, got {src.count(a)}')
    return src.replace(a,b)
def patch(ega,start=640):
    if start not in (160,320,640):raise ValueError('invalid SL/2 width')
    asm=ega/'TSOFT.ASM'; cu=ega/'TCURSOR.ASM'; df=ega/'TSOFT.DEF'
    s=asm.read_text(encoding='latin1'); c=cu.read_text(encoding='latin1'); d=df.read_text(encoding='latin1')
    s=sub(s,'enabled_flag db 0',f'public t2_active,t2_row_bytes,t2_page\nt2_active dw {start}\nt2_row_bytes dw {start//2}\nt2_page dw '+('0a000h' if start==640 else '0b800h')+'\nenabled_flag db 0')
    # Use the exact tested span packer. Once DS holds the canonical shadow,
    # use the relocated segment of Data, not SS, to find the active width.
    for name in ('flush','keep','kcols','cols'):
        a=s.index('\n'+name+'_row:\n')+len('\n'+name+'_row:\n')
        b=s.index(name+'_next_row:\n',a)
        old=s[a:b]
        if old.count('t2_row\n')!=1:raise ValueError(name)
        full=name in ('flush','keep')
        ind='    '
        ins=['mov ax,seg t2_active','mov es,ax','mov ax,es:[t2_active]',
             'mov dx,bp' if full else 'mov dx,ss:[bp-2]',
             'xor si,si' if full else 'mov si,ss:[bp-6]',
             'mov bx,80' if full else 'mov bx,ss:[bp-8]','call t2_span']
        s=s[:a]+''.join(ind+i+'\n' for i in ins)+s[b:]
    s=sub(s,'FlushColumns endp\n','FlushColumns endp\n'+(D/'T2SPAN.INC').read_text()+'\n')
    s=sub(s,'    mov dx,320                ; T2PATCH: VRAM row bytes','    mov dx,t2_row_bytes')
    s=sub(s,'    mov ax,size GDIINFO\n    jmp enable_done','''    les di,device
    mov ax,t2_active
    mov es:[di+8],ax              ; GDIINFO.dpHorzRes, caller-owned
    mov ax,size GDIINFO
    jmp enable_done''')
    s=sub(s,'enable_device:\n','''enable_device:
    call t2_guard
    or ax,ax
    jnz t2_allowed
    jmp enable_done               ; AX=0; leave registers/VRAM untouched
t2_allowed:
''')
    a=s.index('    mov si,offset physical_device')
    a=s.index('    pop ds\n',a)+len('    pop ds\n')
    s=s[:a]+'''    les di,device
    mov ax,t2_active
    mov es:[di].bmWidth,ax
    mov shadow_device.bmWidth,ax
'''+s[a:]
    anchor='    mov ax,000ah              ; T2PATCH: BIOS mode 0Ah (640x200 timing)'
    s=sub(s,anchor,'''    cmp t2_active,320
    je t2_set_09
    cmp t2_active,160
    jne t2_hi
    mov ax,8
    jmp short t2_low_mode
t2_set_09:
    mov ax,9
t2_low_mode:
    push ax
    int 10h
    mov ah,0fh
    int 10h
    pop dx
    cmp al,dl
    jne t2_low_failed
    xor bx,bx
t2_low_pal:
    mov bh,bl
    mov ax,1000h
    int 10h
    inc bl
    cmp bl,16
    jb t2_low_pal
    jmp t2_new_mode
t2_low_failed:
    mov al,old_mode
    xor ah,ah
    int 10h
    mov ax,ScratchSel
    or ax,ax
    jz t2_low_no_sel
    cCall FreeSelector,<ax>
    mov ScratchSel,0
t2_low_no_sel:
    xor ax,ax
    jmp enable_done
t2_hi:
'''+anchor)
    anchor='    mov cx,32000\n    cld\n    rep stosw\n    pop es\n'
    s=sub(s,anchor,anchor+'t2_new_mode:\n')
    end='sEnd InitSeg'
    s=sub(s,end,(D/'T2GUARD.INC').read_text()+'''
; AX = accepted width, zero = invalid/busy; query 0 never changes state.
; Export is opt-in, not the original Tandy ABI.
cProc T2ModeWidth,<FAR,PUBLIC,WIN,PASCAL>
    parmW requested
cBegin
    mov ax,requested
    or ax,ax
    jz t2_query_width
    cmp enabled_flag,0
    jne t2_set_no
    cmp ax,640
    je t2_set_high
    cmp ax,320
    je t2_set_banked
    cmp ax,160
    jne t2_set_no
t2_set_banked:
    mov t2_page,0b800h
    jmp short t2_publish
t2_set_high:
    mov t2_page,0a000h
t2_publish:
    mov t2_active,ax
    shr ax,1
    mov t2_row_bytes,ax
t2_query_width:
    mov ax,t2_active
    jmp short t2_set_done
t2_set_no:
    xor ax,ax
t2_set_done:
cEnd
'''+end)
    c=sub(c,'    externB enabled_flag','    externW t2_active\n    externW t2_page\n    externW t2_row_bytes\n    externB enabled_flag')
    c=sub(c,'    mov dx,320                ; T2PATCH: linear 320-byte rows\n    mul dx\n    mov di,ax','''    cmp t2_active,640
    jne tc_bank
    mov dx,320
    mul dx
    mov di,ax
    jmp short tc_scan_done
tc_bank:
    cmp t2_active,160
    jne tc_four
    mov bx,ax
    and bx,1
    mov cl,13
    shl bx,cl
    shr ax,1
    mov dx,80
    jmp short tc_banked_row
tc_four:
    mov bx,ax
    and bx,3
    mov cl,13
    shl bx,cl
    shr ax,1
    shr ax,1
    mov dx,160
tc_banked_row:
    mul dx
    mov di,ax
    add di,bx
tc_scan_done:''')
    c=sub(c,'    mov ax,0A000h             ; T2PATCH: the Video II page','    mov ax,t2_page',2)
    c=sub(c,'    cmp tc_right,640\n    jle tcd_right\n    mov tc_right,640','    mov ax,t2_active\n    cmp tc_right,ax\n    jle tcd_right\n    mov tc_right,ax')
    c=sub(c,'cmp dx,320                ; T2PATCH','cmp dx,t2_row_bytes',2)
    c=sub(c,'cmp cx,320                ; T2PATCH','cmp cx,t2_row_bytes')
    d=sub(d,' UserRepaintDisable @500\n',' UserRepaintDisable @500\n T2ModeWidth @510\n')
    rp=ega.parent/'SDIB88.ASM';r=rp.read_text(encoding='latin1')
    r=sub(r,'extrn enabled_flag:BYTE','extrn enabled_flag:BYTE\nextrn t2_active:WORD')
    r=sub(r,'cmp bx,640\n    jle sd_clip_right\n    mov bx,640','cmp bx,t2_active\n    jle sd_clip_right\n    mov bx,t2_active')
    from importlib.machinery import SourceFileLoader
    s=SourceFileLoader('sl2wit',str(D/'WITNESS.PY')).load_module().driver(s,sub)
    for p,t in ((asm,s),(cu,c),(df,d),(rp,r)):p.write_bytes(t.replace('\n','\r\n').encode('latin1'))
if __name__=='__main__':patch(Path(sys.argv[1]),int(sys.argv[2]))
