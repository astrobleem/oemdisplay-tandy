"""Build the isolated ColorPlus ordinary mixed-color witness, not CPPAN."""
from pathlib import Path
from importlib.machinery import SourceFileLoader
import argparse,fcntl,shutil

HERE=Path(__file__).resolve().parent
txn=SourceFileLoader('mode_txn',str(HERE.parent/'win-txn/BUILD.PY')).load_module()
base=txn.base
stage_txn=txn.stage
witness_txn=txn.witness

def stage(ega,fault):
    stage_txn(ega,fault)
    p=ega/'TSOFT.ASM'
    s=base.read(p)
    def one(a,b):
        nonlocal s
        s=base.one(s,a,b)
    one('cp_boot_h dw 400','cp_boot_h dw 200')
    one("cpboot_section db 'ColorPlus viewport',0","cpboot_section db 'ColorPlus mode trial',0")
    one('    mov es:[di+10],ax\n    cmp cp_boot_w,320','    mov es:[di+10],ax\n    mov word ptr es:[di+6],180\n    cmp cp_boot_w,320')
    one('    cmp cp_boot_w,320\n    jne cp_full_origin\n    xor ax,ax\n    xor dx,dx\ncp_full_origin:', '    xor ax,ax\n    xor dx,dx')
    one('xyc_x0:\n    add si,40\n    cmp dx,si','''xyc_x0:
    push ax
    push cx
    mov cx,3
    mov ax,cp_boot_w
    shr ax,cl
    pop cx
    add si,ax
    pop ax
    cmp dx,si''')
    one('    shl ax,1\n    add di,ax\n    and di,01fffh','''    cmp word ptr ss:[bp-22],640
    je xy_addr
    shl ax,1
xy_addr:
    add di,ax
    and di,01fffh''')
    one('FlushShadow endp\n','''FlushShadow endp
cp_represent proc far
    call FlushShadow
    retf
cp_represent endp
''')
    one('    sub sp,24\n    cmp enabled_flag,0','    sub sp,24\n    mov si,cp_boot_w\n    mov ss:[bp-22],si\n    cmp enabled_flag,0')
    one('xyc_group:\n    pp_byte\n    cmp word ptr ss:[bp-18],0','''xyc_group:
    cmp word ptr ss:[bp-22],640
    jne xy_narrow
    ; One pixel per bit per plane; four-color projection is lossless in
    ; GDI's four-plane shadow, not in the physical display.
    mov al,[si+80]     ; green -> physical plane 0 (cyan)
    mov ah,[si]        ; red -> physical plane 1 (magenta)
    mov bl,al
    or bl,ah
    not bl
    and bl,[si+160]
    and bl,[si+240]   ; bright blue without green/red projects to white.
    or al,bl
    or ah,bl
    stosb
    mov es:[di+3fffh],ah
    jmp short xy_dot
xy_narrow:
    pp_byte
xy_dot:
    cmp word ptr ss:[bp-18],0''')
    one('''    mov dx,3ddh
    mov al,10h                ; Plantronics 320x200x16 on
    out dx,al
    mov cp_programmed,1''','''    call cp_switch_scanout
    mov cp_programmed,1''')
    one('    mov es:[di+2],dx\n    mov word ptr es:[di+4],320','    mov es:[di+2],dx\n    mov ax,cp_boot_w\n    mov es:[di+4],ax')
    one('    mov ax,4351h\n    jmp cp_gate_exit','    mov ax,434Dh\n    jmp cp_gate_exit')
    one('cProc CpCommitShape,','cProc CpCommitMode,')
    one('    cmp ax,7\n    jne cpc_fail\n    cmp xy_copy_mode,0\n    jne cpc_fail\n    cmp hp_enabled,0\n    jne cpc_fail',
        '    cmp ax,7\n    cp_need je,cpc_fail\n    cmp xy_copy_mode,0\n    cp_need je,cpc_fail\n    cmp hp_enabled,0\n    cp_need je,cpc_fail')
    one('    cmp height,400\n    cp_need je,cpc_end\n    cmp leftpx,320\n    cp_need jbe,cpc_end\n    test leftpx,7\n    cp_need jz,cpc_end\n    cmp toppx,200\n    cp_need jbe,cpc_end\n    test toppx,3\n    cp_need jz,cpc_end','    cmp height,200\n    cp_need je,cpc_end\n    cmp leftpx,0\n    cp_need je,cpc_end\n    cmp toppx,0\n    cp_need je,cpc_end')
    one('    mov ax,width\n    mov bx,height\n    call cpc_latch\n    mov ax,leftpx\n    mov dx,toppx\n    call hp_set','''    cmp xBefore,0
    jne cpc_fail
    cmp yBefore,0
    jne cpc_fail
    call cursor_hide
    mov ax,width
    mov bx,height
    call cpc_latch
    call cp_switch_scanout
    call cp_represent
    call cursor_show''')
    one('    mov ax,beforeW\n    mov bx,beforeH\n    call cpc_latch\n    mov ax,xBefore\n    mov dx,yBefore\n    call hp_set','''    call cursor_hide
    mov ax,beforeW
    mov bx,beforeH
    call cpc_latch
    call cp_switch_scanout
    call cp_represent
    call cursor_show''')
    one('cpc_latch endp\n','''cpc_latch endp

; The extension register is write-only. Mode-04 timing is never changed
; between the two ordinary ColorPlus modes. No BIOS Enable/Disable here.
cp_switch_scanout proc near
    mov dx,03d9h
    mov al,30h
    out dx,al
    mov dx,03ddh
    mov al,10h
    cmp cp_boot_w,320
    je cp_scan_ready
    mov al,20h
cp_scan_ready:
    out dx,al
    ret
cp_switch_scanout endp
''')
    base.write(p,s)
    p=ega/'TSOFT.DEF'
    t=base.one(base.read(p),' CpCommitShape @533',' CpCommitMode @533')
    t=base.one(t,'Panning 640x400 desktop / 320x200 software view','ColorPlus 320x200x16 / 640x200x4 owned mode trial')
    base.write(p,t)

    p=ega/'TCURSOR.ASM'
    s=base.read(p)
    one('    externW hp_top','    externW hp_top\n    externW cp_boot_w')
    one('    cmp tc_right,320\n    jle tcd_right\n    mov tc_right,320','    mov ax,cp_boot_w\n    cmp tc_right,ax\n    jle tcd_right\n    mov tc_right,ax')
    one('    shr ax,1                  ; PCPPATCH: 4 pixels per byte\n    mov tc_save_xbyte,ax','    shr ax,1\n    cmp cp_boot_w,640\n    jne tcd_ax_byte\n    shr ax,1\ntcd_ax_byte:\n    mov tc_save_xbyte,ax')
    one('    shr bx,1\n    shr bx,1\n    sub bx,ax','    shr bx,1\n    shr bx,1\n    cmp cp_boot_w,640\n    jne tcd_bx_byte\n    shr bx,1\ntcd_bx_byte:\n    sub bx,ax')
    one('    mov di,tc_row_offset\n    add di,ax\n    and cl,3\n    shl cl,1\n    mov dl,0C0h\n    shr dl,cl','''    cmp cp_boot_w,640
    jne tcd_pair
    shr ax,1
    and cl,7
    mov dl,80h
    jmp short tcd_mask
tcd_pair:
    and cl,3
    shl cl,1
    mov dl,0c0h
tcd_mask:
    mov di,tc_row_offset
    add di,ax
    shr dl,cl''')
    base.write(p,s)

def witness(w,tools,res,dosbox):
    txn.witness(w,tools,res,dosbox,controller=HERE/'CPMODE.C',stock=HERE/'STOCKDC.H')
    assert 'C4059' not in base.read(w/'BUILD.LOG'), 'segment-losing Win16 cast is not admissible'


if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    for n in ('repo','tools','dosbox','lease','out'):
        ap.add_argument('--'+n,type=lambda s:Path(s).resolve(),required=True)
    ap.add_argument('--reuse-driver',type=lambda s:Path(s).resolve())
    a=ap.parse_args()
    if a.reuse_driver:
        a.out.mkdir()
        drv=a.reuse_driver/'CPPANG.DRV'
        assert drv.is_file() and '0 Severe  Errors' in base.read(a.reuse_driver/'renderer/EGA/BUILD0.LOG')
        shutil.copyfile(drv,a.out/'CPPANG.DRV')
        with a.lease.open('r+b') as let:
            fcntl.flock(let,fcntl.LOCK_EX)
            witness(a.out/'witness',a.reuse_driver/'view',a.reuse_driver/'resources',a.dosbox)
    else:
        base.stage=stage;base.make_witness=witness
        options=vars(a).copy();options.pop('reuse_driver')
        base.build(**options)
    print('ColorPlus private mixed-mode candidate: both exact cold qualifications still required.')
