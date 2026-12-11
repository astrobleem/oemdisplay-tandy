"""Standalone Yamaha panning stage over the audited 160x200 OEM raster."""
from pathlib import Path
import importlib.machinery
HERE=Path(__file__).resolve().parent
def one(s,a,b):
    if s.count(a)!=1: raise ValueError((a,s.count(a)))
    return s.replace(a,b)
def put(p,s):
    p.write_bytes(s.replace("\n","\r\n").encode("latin1"))
def module(path):
    return importlib.machinery.SourceFileLoader("yb_"+path.stem,str(path)).load_module()
def stage(renderer,res):
    ega=renderer/"EGA"
    p=ega/"TSOFT.ASM";s=p.read_text(encoding="latin1")
    for a,b in (
        ("SCREEN_WIDTH equ 160","SCREEN_WIDTH equ 320"),
        ("SCREEN_HEIGHT equ 200","SCREEN_HEIGHT equ 400"),
        ("SCREEN_W_BYTES equ 20","SCREEN_W_BYTES equ 40"),
        ("shadow_bits db 16000 dup (0)","shadow_bits db 64000 dup (0)"),
        ("BITMAP <0,160,200,20,4,1,0,4000","BITMAP <0,320,400,40,4,1,0,16000"),
        ("BITMAP <1,160,200,20,4,1,0,4000","BITMAP <1,320,400,40,4,1,0,16000"),
        ("    mov cx,8000\n    cld\n    rep stosw","    mov cx,32000\n    cld\n    rep stosw"),
        ("old_mode db 3","""old_mode db 3
public yp_left,yp_top,yp_w,yp_h
yp_left dw 0
yp_top dw 0
yp_w dw 320
yp_h dw 400
yp_armed db 0
yp_live db 0
yp_latched db 0""")):s=one(s,a,b)
    i=s.index("public FlushShadow,FlushRows")
    j=s.index("FlushColumns endp",i)+len("FlushColumns endp")
    s=s[:i]+(HERE/"YAMVIEW.INC").read_text().rstrip()+s[j:]
    s=one(s,"cProc TEnable,",(HERE/"YAMHW.INC").read_text()+"\n"+(HERE/"YAMBOOT.INC").read_text()+"\ncProc TEnable,")
    i=s.index("cProc TEnable,");j=s.index("cProc TDisable,",i)
    t=s[i:j]
    t=one(t,"cBegin\n","cBegin\n    call yp_select\n")
    t=one(t,"    mov ax,size GDIINFO\n    jmp enable_done","""    les di,device
    mov ax,yp_w
    mov es:[di+8],ax
    mov ax,yp_h
    mov es:[di+10],ax
    cmp yp_w,160
    je yp_fixed_info
    mov word ptr es:[di+4],480
    mov word ptr es:[di+6],360
yp_fixed_info:
    mov ax,size GDIINFO
    jmp enable_done""")
    t=one(t,"enable_device:\n    push ds","""enable_device:
    cmp yp_armed,1
    je yp_enabled_arm
    jmp yp_enable_reject
yp_enabled_arm:
    call GetWinFlags
    test ax,1
    jz yp_real
    jmp yp_enable_reject
yp_real:
    mov ax,40h
    mov es,ax
    cmp word ptr es:[63h],03d4h
    je yp_color_base
    jmp yp_enable_reject
yp_color_base:
    les di,device
    push ds""")
    t=one(t,"    pop ds\n    mov ax,seg shadow_bits","""    pop ds
    les di,device
    mov ax,yp_w
    mov es:[di].bmWidth,ax
    mov shadow_device.bmWidth,ax
    mov ax,yp_h
    mov es:[di].bmHeight,ax
    mov shadow_device.bmHeight,ax
    mov ax,seg shadow_bits""")
    t=one(t,"    cmp enabled_flag,0\n    jne enable_ok\n","""    cmp enabled_flag,0
    je yp_first_enable
    call yp_mode
    or ax,ax
    jnz enable_ok
    jmp yp_enable_reject
yp_first_enable:
""")
    t=one(t,"    mov ax,0008h\n    int 10h","""    call YamEnter
    call yp_mode
    or ax,ax
    jnz yp_mode_armed
    call YamLeave
    mov al,old_mode
    xor ah,ah
    int 10h
    mov ax,ScratchSel
    or ax,ax
    jz yp_enable_reject
    cCall FreeSelector,<ax>
    mov ScratchSel,0
    jmp yp_enable_reject
yp_mode_armed:
    mov yp_left,0
    mov yp_top,0""")
    t=one(t,"    mov ax,1\nenable_done:","    mov ax,1\n    jmp short enable_done\nyp_enable_reject:\n    xor ax,ax\nenable_done:")
    s=s[:i]+t+s[j:]
    s=one(s,"    mov word ptr diag_markers+2,2222h\n    pushf",
            "    mov word ptr diag_markers+2,2222h\n    cmp enabled_flag,0\n    je disable_done\n    pushf")
    s=one(s,"    mov al,old_mode\n    xor ah,ah\n    int 10h\n    mov ax,ScratchSel\n    or ax,ax\n    jz disable_done",
            "    call YamLeave\n    mov al,old_mode\n    xor ah,ah\n    int 10h\n    mov ax,ScratchSel\n    or ax,ax\n    jz disable_done")
    i=s.index("cProc TControl,");j=s.index("cProc DeviceBitmap,",i)
    t=s[i:j]
    t=one(t,"    cmp bx,GETCOLORTABLE\n    je control_ok\n    jmp control_done\ncontrol_color:",'''    cmp bx,GETCOLORTABLE
    jne yp_query_pan
    jmp control_ok
yp_query_pan:
    cmp bx,05860h
    je yp_pan_supported
    jmp control_done
yp_pan_supported:
    jmp control_ok
control_color:
    cmp bx,05860h
    jne yp_other_control
    mov ax,es
    or ax,di
    jz yp_control_reject
    call yp_mode
    or ax,ax
    jz yp_control_reject
    cmp enabled_flag,0
    je yp_control_reject
    mov ax,es:[di]
    cmp ax,0ffffh
    je yp_reply
    cmp yp_w,160
    je yp_control_reject
    push ax
    push es
    push di
    les di,output
    mov ax,es
    or ax,di
    pop di
    pop es
    pop ax
    jz yp_control_reject
    mov dx,es:[di+2]
    call yp_move
yp_reply:
    les di,output
    mov ax,es
    or ax,di
    jz yp_control_reject
    mov ax,yp_left
    mov es:[di],ax
    mov ax,yp_top
    mov es:[di+2],ax
    mov word ptr es:[di+4],160
    mov word ptr es:[di+6],200
    mov ax,yp_w
    mov es:[di+8],ax
    mov ax,yp_h
    mov es:[di+10],ax
    jmp short control_ok
yp_control_reject:
    xor ax,ax
    jmp short control_done
yp_other_control:
''')
    t=one(t,"    cmp bx,QUERYESCSUPPORT\n    je control_ok\n","    cmp bx,QUERYESCSUPPORT\n    jne yp_query_table\n    jmp control_ok\nyp_query_table:\n")
    s=s[:i]+t+s[j:]
    s=one(s,"sEnd InitSeg\n",(HERE/"YLDRIVE.INC").read_text()+"\nsEnd InitSeg\n")
    if s.lower().count("mov ax,0b800h\n    mov es,ax")!=1 or "mov ax,0b000h" in s.lower():
        raise ValueError("Unexpected native aperture")
    put(p,s)
    p=ega/"TCURSOR.ASM";t=p.read_text(encoding="latin1")
    t=one(t,"    externB enabled_flag\n","    externB enabled_flag\n    externW yp_left\n    externW yp_top\n")
    t=one(t,"    sub ax,tc_hot_x\n    mov tc_origin_x","    sub ax,tc_hot_x\n    sub ax,yp_left\n    mov tc_origin_x")
    t=one(t,"    sub ax,tc_hot_y\n    mov tc_origin_y","    sub ax,tc_hot_y\n    sub ax,yp_top\n    mov tc_origin_y")
    put(p,t)
    p=renderer/"SDIB88.ASM";t=p.read_text(encoding="latin1")
    t=one(t,"extrn enabled_flag:BYTE\n","extrn enabled_flag:BYTE\nextrn yp_w:WORD\nextrn yp_h:WORD\n")
    for side,limit,dim in (("right",160,"w"),("bottom",200,"h")):
        t=one(t,f"    cmp bx,{limit}\n    jle sd_clip_{side}\n    mov bx,{limit}\n",
                f"    cmp bx,yp_{dim}\n    jle sd_clip_{side}\n    mov bx,yp_{dim}\n")
    put(p,t)
    p=ega/"TSOFT.DEF";t=p.read_text(encoding="latin1")
    t=one(t,"Tandy 160x200 16-color software raster","Yamaha B800 private viewport")
    t=one(t," CheckCursor @104\n"," CheckCursor @104\n YamViewportReady @516\n YamCommitShape @517\n")
    put(p,t)
    module(HERE/"YAMCUR.PY").stage(res)
