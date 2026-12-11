"""Isolated overlay for the exact fixed 640×200×2 staged renderer."""
from pathlib import Path
import argparse

HERE=Path(__file__).resolve().parent

def read(p):return p.read_bytes().decode("latin1").replace("\r\n","\n")
def write(p,s):p.write_bytes(s.replace("\n","\r\n").encode("latin1"))

def port(renderer):
    d=renderer/"EGA"
    asm=d/"TSOFT.ASM"
    s=read(asm)
    def sub(a,b,n=1):
        nonlocal s
        if s.count(a)!=n:raise ValueError((a,s.count(a),n))
        s=s.replace(a,b)
    sub("public shadow_device\n","public mono_width\nmono_width dw 640\npublic shadow_device\n")
    sub("    ; Only the low logical plane is visible in 640x200 mono.\n    mov cx,80\nflush_byte:\n    rep movsb\nflush_next_row:\n    add si,240",
        """    ; Full canonical pitch stays four planes / 320 bytes per row.
    mov ax,seg mono_width
    mov es,ax
    mov bx,es:mono_width
    mov ax,0b800h
    mov es,ax
    call CgaTwoInkRow
flush_next_row:
    add si,320""")
    for proc in ("FlushRetainRows","FlushRetainColumns","FlushColumns"):
        sub(proc+" proc near\n",proc+""" proc near
    ; 320 maps two physical bytes per logical byte. Keep legacy cursor
    ; retain/partial columns only in the byte-identical native 640 mode.
    cmp mono_width,320
    jne """+proc+"""_mono_wide
    jmp FlushRows
"""+proc+"_mono_wide:\n")
    for reg,count in (("ax",1),("bx",1),("dx",2),("cx",1)):
        sub(f"cmp {reg},SCREEN_WIDTH",f"cmp {reg},mono_width",count)
    sub("    cmp x,SCREEN_WIDTH\n","    mov ax,mono_width\n    cmp x,ax\n")
    sub("    cmp word ptr es:[di].right,SCREEN_WIDTH\n","    mov ax,mono_width\n    cmp word ptr es:[di].right,ax\n")
    sub("sEnd Code\n",read(HERE/"CGROW.INC")+"\n"+read(HERE/"CGSET.INC")+"\nsEnd Code\n")
    # On subsequent Enable, copy coherent fields without clearing backing.
    sub("    mov ax,size GDIINFO\n    jmp enable_done","""    les di,device
    mov ax,mono_width
    mov es:[di+8],ax
    mov es:[di+52],ax
    mov es:[di+60],ax
    mov ax,size GDIINFO
    jmp enable_done""")
    sub("    mov ax,seg shadow_bits\n    mov word ptr shadow_device.bmBits+2,ax","""    les di,device
    mov ax,mono_width
    mov es:[di].bmWidth,ax
    mov shadow_device.bmWidth,ax
    mov ax,seg shadow_bits
    mov word ptr shadow_device.bmBits+2,ax""")
    write(asm,s)
    defs=d/"TSOFT.DEF"
    s=read(defs)
    sub(" CheckCursor @104\n"," CheckCursor @104\n CgMonoWidth @534\n")
    write(defs,s)
    cursor=d/"TCURSOR.ASM"
    s=read(cursor)
    sub("    externB enabled_flag","    externB enabled_flag\n    externW mono_width")
    sub("    cmp tc_right,640\n    jle tcd_right\n    mov tc_right,640",
        "    mov ax,mono_width\n    cmp tc_right,ax\n    jle tcd_right\n    mov tc_right,ax")
    sub("""    mov ax,tc_left
    shr ax,1
    shr ax,1
    shr ax,1
    mov tc_save_xbyte,ax
    mov bx,tc_right
    dec bx
    shr bx,1
    shr bx,1
    shr bx,1""","""    mov cl,3
    cmp mono_width,320
    jne tcd_save_shift
    mov cl,2
tcd_save_shift:
    mov ax,tc_left
    shr ax,cl
    mov tc_save_xbyte,ax
    mov bx,tc_right
    dec bx
    shr bx,cl""")
    sub("""    mov ax,tc_work_x
    mov cx,ax
    and cx,7
    xor cx,7
    mov bh,1""","""    mov ax,tc_work_x
    mov cx,ax
    cmp mono_width,320
    jne tcd_pixel_mono
    and cx,3
    xor cx,3
    shl cx,1
    mov bh,3
    shl bh,cl
    shr ax,1
    shr ax,1
    jmp short tcd_addr_ready
tcd_pixel_mono:
    and cx,7
    xor cx,7
    mov bh,1""")
    sub("    mov di,tc_row_offset\n","tcd_addr_ready:\n    mov di,tc_row_offset\n")
    write(cursor,s)
    dib=renderer/"SDIB88.ASM"
    s=read(dib)
    sub("extrn enabled_flag:BYTE\n","extrn enabled_flag:BYTE\nextrn mono_width:WORD\n")
    sub("    cmp bx,640\n    jle sd_clip_right\n    mov bx,640\n",
        "    cmp bx,mono_width\n    jle sd_clip_right\n    mov bx,mono_width\n")
    write(dib,s)

if __name__=="__main__":
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("renderer",type=Path)
    a=ap.parse_args()
    port(a.renderer)
