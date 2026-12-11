"""Private staged B800 ordinary depth/width candidate. Keep panning branch unchanged."""
from pathlib import Path
import importlib.machinery,sys
R=Path(__file__).resolve().parent
S=R
def load(name,p):return importlib.machinery.SourceFileLoader(name,str(p)).load_module()
def one(s,a,b):
 if s.count(a)!=1:raise ValueError((a,s.count(a)))
 return s.replace(a,b)
def out(p,s):p.write_bytes(s.replace("\n","\r\n").encode("latin1"))
def port(renderer):
 a=renderer/"EGA/TSOFT.ASM";s=a.read_text("latin1")
 s=one(s,"yp_h dw 400","yp_h dw 200")
 # Distinct fixture only, rejects ordinary OEM install.
 s=one(s,"yp_section db 'Yamaha B800 viewport',0","yp_section db 'Yamaha B800 ordinary',0")
 s=one(s,"""    mov ax,yp_h
    mov es:[di+10],ax
    cmp yp_w,160
    je yp_fixed_info
    mov word ptr es:[di+4],480
    mov word ptr es:[di+6],360
yp_fixed_info:""","""    mov ax,yp_h
    mov es:[di+10],ax
    mov word ptr es:[di+4],240
    mov word ptr es:[di+6],180""")
 s=one(s,"    call YamEnter\n    call yp_mode","    call YamEnter\n    call yow_program\n    call yp_mode")
 # No viewport movement is defined in this ordinary profile. A screen
 # query remains an independent receipt of the selected geometry.
 s=one(s,"""    cmp ax,0ffffh
    je yp_reply
    cmp yp_w,160""","""    cmp ax,0ffffh
    je yp_reply
    jmp yp_control_reject
    cmp yp_w,160""")
 s=one(s,"    mov word ptr es:[di+4],160\n    mov word ptr es:[di+6],200",
          "    mov ax,yp_w\n    mov es:[di+4],ax\n    mov word ptr es:[di+6],200")
 s=one(s,"""yp_clip_right:
    add si,20
    cmp dx,si""","""yp_clip_right:
    add si,20
    cmp yp_w,320
    jne yow_clip_right
    add si,20
yow_clip_right:
    cmp dx,si""")
 s=one(s,"""    shl cx,1
    shl cx,1
    mov ss:[bp-14],cx""","""    shl cx,1
    cmp yp_w,320
    je yow_x_ready
    shl cx,1
yow_x_ready:
    mov ss:[bp-14],cx""")
 # Flush uses shadow DS, not driver DS. Put both target choice and
 # mapping in safe storage (SS for latched width, CS for palette map).
 s=one(s,"    sub sp,14\n    cmp enabled_flag,0","    sub sp,16\n    mov ax,yp_w\n    mov ss:[bp-16],ax\n    mov ax,ss:[bp+16]\n    cmp enabled_flag,0")
 # The original saved AX is at bp+16 (ES,DS,DI,SI,DX,CX,BX,AX).
 # Recover AX statically rather than relying on a transient register.
 s=one(s,"    mov ax,ss:[bp+16]\n    cmp enabled_flag,0",
          "    mov ax,ss:[bp+16]\n    cmp enabled_flag,0")
 # Derive nearest of indices 0,11,13,15 directly from the exact existing
 # RGB333 custom native palette, without inventing a second 16-color map.
 rgb=((0,0,0),(0,0,5),(0,5,0),(0,5,5),(5,0,0),(5,0,5),(5,2,0),(5,5,5),
      (2,2,2),(2,2,7),(2,7,2),(2,7,7),(7,2,2),(7,2,7),(7,7,2),(7,7,7))
 low=(0,11,13,15)
 cm=[min(range(4),key=lambda j:sum((a-b)**2 for a,b in zip(q,rgb[low[j]]))) for q in rgb]
 s=one(s,"yp_emit_group:\n    mov ah,[si]","""yp_emit_group:
    cmp word ptr ss:[bp-16],320
    jne yow_emit_group16
    jmp yow_emit_group4
yow_emit_group16:
    mov ah,[si]""")
 s=one(s,"""    endm
    inc si
    dec cx
    jz yp_emit_row_done
    jmp yp_emit_group
yp_emit_row_done:""","""    endm
    jmp yow_group_done
yow_emit_group4:
    mov ah,[si]
    mov bl,[si+40]
    mov bh,[si+80]
    mov dh,[si+120]
    push bx
    ; Use BX as the table base momentarily, preserving plane shifts
    ; through byte saves. No xlat or segment-assumption hidden here.
    pop bx
    rept 2
      xor dl,dl
      rept 4
        get_nibble
        push si
        xor ah,ah
        mov si,ax
        mov al,cs:yow_map[si]
        pop si
        ; Preserve the shifted plane byte in AH across index lookup:
        ; emitted macro is replaced with the audited version below.
        shl dl,1
        shl dl,1
        or dl,al
      endm
      mov al,dl
      stosb
    endm
yow_group_done:
    inc si
    dec cx
    jz yp_emit_row_done
    jmp yp_emit_group
yp_emit_row_done:""")
 s=one(s,"    push bx\n    ; Use BX as the table base momentarily, preserving plane shifts\n    ; through byte saves. No xlat or segment-assumption hidden here.\n    pop bx\n","")
 s=one(s,"""        push si
        xor ah,ah
        mov si,ax
        mov al,cs:yow_map[si]
        pop si
        ; Preserve the shifted plane byte in AH across index lookup:
        ; emitted macro is replaced with the audited version below.""","""        push ax
        push si
        xor ah,ah
        mov si,ax
        mov al,cs:yow_map[si]
        pop si
        mov byte ptr ss:[bp-15],al
        pop ax
        mov al,byte ptr ss:[bp-15]""")
 # Scratch byte must not overlap latched width; use a separate stack word.
 s=one(s,"sub sp,16\n    mov ax,yp_w","sub sp,18\n    mov ax,yp_w").replace("[bp-15]","[bp-17]")
 s=one(s,"FlushColumns endp\n","FlushColumns endp\nyow_map db "+",".join(map(str,cm))+"\n")
 # Test-only coherent mutation of the driver descriptor and native scanout.
 # The original code checks guard and shadow identity before publishing.
 s=one(s,"    cmp bx,400\n    ylt_need je,ylt_fail\n    cmp yp_left,160","    cmp bx,200\n    ylt_need je,ylt_fail\n    cmp yp_left,0")
 s=one(s,"    cmp yp_top,200\n    ylt_need jbe,ylt_fail","    cmp yp_top,0\n    ylt_need je,ylt_fail")
 s=one(s,"    cmp yp_left,0\n    ylt_need jbe,ylt_fail","    cmp yp_left,0\n    ylt_need je,ylt_fail")
 s=one(s,"    cmp bx,400\n    ylt_need je,ylt_fail\n    cmp newx,160\n    ylt_need jbe,ylt_fail","    cmp bx,200\n    ylt_need je,ylt_fail\n    cmp newx,0\n    ylt_need je,ylt_fail")
 s=one(s,"    cmp newy,200\n    ylt_need jbe,ylt_fail","    cmp newy,0\n    ylt_need je,ylt_fail")
 s=one(s,"""    call ylt_latch
    mov ax,newx
    mov dx,newy
    call far ptr yp_move""","""    call cursor_hide
    call ylt_latch
    call yow_program
    call far ptr yow_flush
    call cursor_show""")
 s=one(s,"""    call ylt_latch
    mov ax,oldx
    mov dx,oldy
    call far ptr yp_move
    jmp short ylt_fail""","""    call cursor_hide
    call ylt_latch
    call yow_program
    call far ptr yow_flush
    call cursor_show
    jmp short ylt_fail""")
 # Compatible mode control only. BIOS family stays mode 04; selected
 # native raster and real RGB footprint rechecked by host in fixtures.
 s=one(s,"ylt_latch endp\n","""ylt_latch endp

yow_program proc near
    pushf
    cli
    push ax
    push dx
    mov dx,03d8h
    mov al,04ah
    cmp yp_w,160
    je yow_program_mode
    mov al,0ah
yow_program_mode:
    out dx,al
    inc dx
    xor al,al
    cmp yp_w,160
    je yow_program_col
    mov al,30h
yow_program_col:
    out dx,al
    pop dx
    pop ax
    popf
    ret
yow_program endp
""")
 s=one(s,"FlushShadow endp\n","FlushShadow endp\nyow_flush proc far\n    call FlushShadow\n    retf\nyow_flush endp\n")
 out(a,s)
 a=renderer/"EGA/TCURSOR.ASM";s=a.read_text("latin1")
 s=one(s,"    externW yp_top\n","    externW yp_top\n    externW yp_w\n")
 s=one(s,"    cmp tc_right,160\n    jle tcd_right\n    mov tc_right,160",
  "    mov ax,yp_w\n    cmp tc_right,ax\n    jle tcd_right\n    mov tc_right,ax")
 s=one(s,"    shr ax,1\n    mov tc_save_xbyte,ax","    shr ax,1\n    cmp yp_w,320\n    jne yow_tc_left\n    shr ax,1\nyow_tc_left:\n    mov tc_save_xbyte,ax")
 s=one(s,"    shr bx,1\n    sub bx,ax","    shr bx,1\n    cmp yp_w,320\n    jne yow_tc_right\n    shr bx,1\nyow_tc_right:\n    sub bx,ax")
 s=one(s,"""    mov ax,tc_work_x
    shr ax,1
    mov di,tc_row_offset""","""    mov ax,tc_work_x
    cmp yp_w,320
    je yow_tc_packed
    shr ax,1
    mov di,tc_row_offset""")
 s=one(s,"""    mov es:[di],al
    inc tc_work_x""","""    mov es:[di],al
    jmp short yow_tc_done
yow_tc_packed:
    mov cx,ax
    and cx,3
    shl cx,1
    mov bh,0c0h
    shr bh,cl
    shr ax,1
    shr ax,1
    mov di,tc_row_offset
    add di,ax
    mov al,es:[di]
    test tc_and[si],bl
    jnz yow_tc_xor
    not bh
    and al,bh
    not bh
yow_tc_xor:
    test tc_xor[si],bl
    jz yow_tc_store
    xor al,bh
yow_tc_store:
    mov es:[di],al
yow_tc_done:
    inc tc_work_x""")
 out(a,s)
if __name__=="__main__":
 w=load("yord",S/"YAMWIN.PY"); original=w.load
 def intercept(name,p):
  s=original(name,p)
  if name=="yb_port":
   stage=s.stage
   def both(renderer,res):
    stage(renderer,res);port(renderer)
   s.stage=both
  return s
 w.load=intercept
 w.main()
