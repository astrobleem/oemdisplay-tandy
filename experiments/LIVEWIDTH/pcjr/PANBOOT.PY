"""Opt-in cold profile producer. Does not enable a live control or alter guard."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
def unique(s,a,b):
    if s.count(a)!=1: raise ValueError((a,s.count(a)))
    return s.replace(a,b)
def write(p,s):
    p.write_bytes(s.replace("\n","\r\n").encode("latin1"))
def stage(ega):
    a=ega/"TSOFT.ASM";d=ega/"TSOFT.DEF";p=ega.parent/"SDIB88.ASM"
    s=a.read_text(encoding="latin1")
    s=unique(s,"video_seg dw 0","""video_seg dw 0
public jr_boot_w,jr_boot_h
jr_boot_w dw 640
jr_boot_h dw 400
jr_boot_latched db 0
jr_boot_inq_w dw 0
jr_boot_inq_h dw 0
jr_boot_pdev_w dw 0
jr_boot_pdev_h dw 0""")
    s=unique(s,"xy_row endp\n","xy_row endp\n"+(HERE/"JRROW.INC").read_text()+"\n")
    x=s.index("cProc TEnable,"); y=s.index("cProc TDisable,",x)
    t=s[x:y]
    t=unique(t,"cBegin\n","cBegin\n    call jr_boot_select\n")
    t=unique(t,"    mov ax,size GDIINFO\n    jmp enable_done",'''    les di,device
    mov ax,jr_boot_w
    mov es:[di+8],ax
    mov ax,jr_boot_h
    mov es:[di+10],ax
    cmp jr_boot_w,320
    jne jrboot_inquiry_done
    mov word ptr es:[di+4],240
    mov word ptr es:[di+6],180
jrboot_inquiry_done:
    mov ax,es:[di+8]
    mov jr_boot_inq_w,ax
    mov ax,es:[di+10]
    mov jr_boot_inq_h,ax
    mov ax,size GDIINFO
    jmp enable_done''')
    t=unique(t,"    pop ds\n    mov ax,seg shadow_bits\n",'''    pop ds
    les di,device
    mov ax,jr_boot_w
    mov shadow_device.bmWidth,ax
    mov es:[di].bmWidth,ax
    mov ax,jr_boot_h
    mov shadow_device.bmHeight,ax
    mov es:[di].bmHeight,ax
    mov ax,es:[di].bmWidth
    mov jr_boot_pdev_w,ax
    mov ax,es:[di].bmHeight
    mov jr_boot_pdev_h,ax
    mov ax,seg shadow_bits
''')
    s=s[:x]+t+s[y:]
    s=unique(s,"sEnd InitSeg\n",(HERE/"JRBOOT.INC").read_text()+"\nsEnd InitSeg\n")
    s=unique(s,"hp_set proc far\n    push bx\n    push ds\n    mov bx,seg hp_left\n    mov ds,bx\n",
        '''hp_set proc far
    push bx
    push ds
    mov bx,seg hp_left
    mov ds,bx
    cmp jr_boot_w,320
    jne jrboot_dynamic_pan
    xor ax,ax
    xor dx,dx
jrboot_dynamic_pan:
''')
    s=unique(s,"    je control_hp_out\n    push ax",
        '''    je control_hp_out
    cmp jr_boot_w,320
    jne jrboot_view_can_move
    xor ax,ax
    jmp control_done
jrboot_view_can_move:
    push ax''')
    s=unique(s,"    mov word ptr es:[di+8],640\n    mov word ptr es:[di+10],400\n",
        '''    mov ax,jr_boot_w
    mov es:[di+8],ax
    mov ax,jr_boot_h
    mov es:[di+10],ax
''')
    write(a,s)
    t=d.read_text(encoding="latin1")
    assert "@516" not in t and "@517" not in t
    t=unique(t," JrPanReady @514\n"," JrPanReady @514\n JrBootRow @516\n JrBootInk @517\n")
    write(d,t)
    t=p.read_text(encoding="latin1")
    t=unique(t,"extrn enabled_flag:BYTE\n",
                "extrn enabled_flag:BYTE\nextrn jr_boot_w:WORD\nextrn jr_boot_h:WORD\n")
    for axis,limit,var in (("right",640,"w"),("bottom",400,"h")):
        t=unique(t,f"    cmp bx,{limit}\n    jle sd_clip_{axis}\n    mov bx,{limit}\n",
            f"    cmp bx,jr_boot_{var}\n    jle sd_clip_{axis}\n    mov bx,jr_boot_{var}\n")
    write(p,t)
