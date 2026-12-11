"""Fail-closed runtime aperture checks for the opt-in PCjr PANXY driver."""
from pathlib import Path
import importlib.machinery

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
ORDINAL = 514

def one(s, a, b):
    if s.count(a) != 1:
        raise ValueError(f"PCjr PAN guard anchor matched {s.count(a)} times: {a!r}")
    return s.replace(a, b)

def stage(ega):
    p = ega / "TSOFT.ASM"
    df = ega / "TSOFT.DEF"
    s = p.read_text(encoding="latin1")
    d = df.read_text()
    extra = (HERE / "JRLIVE.INC").read_text()
    # Unlike the original width experiment, a covering block is not enough
    # unless its entire conventional arena chain is well-formed.
    extra = one(extra, "    jnz jr_no\n    mov ax,0f000h",
                "    jz jrpan_real\n    jmp jr_no\njrpan_real:\n    mov ax,0f000h")
    extra = one(extra, "    mov dx,4096\n", "    xor di,di\n    mov dx,4096\n")
    extra = one(extra, "    push es\n    call GetWinFlags", "    push es\n    push di\n    call GetWinFlags")
    extra = one(extra, "    jmp short jr_yes\njr_next:", "    inc di\njr_next:")
    extra = one(extra, "    cmp cx,1800h\n    ja jr_no\njr_yes:", "    or di,di\n    jnz jr_yes\n    cmp cx,1800h\n    ja jr_no\njr_yes:")
    extra = one(extra, "jr_guard_done:\n    pop es", "jr_guard_done:\n    pop di\n    pop es")
    s = one(s, "video_seg dw 0b800h", "video_seg dw 0")
    s = one(s, "cProc TEnable,", extra + "\n" + (HERE / "JRPANG.INC").read_text() + "\ncProc TEnable,")
    s = one(s, "enable_device:\n    push ds", """enable_device:
    cmp enabled_flag,0
    jne jrpan_enable_again
    call jr_guard
    or ax,ax
    jnz jrpan_enable_ok
    jmp jrpan_enable_reject
jrpan_enable_again:
    call jr_pan_ready
    or ax,ax
    jnz jrpan_enable_ok
    jmp jrpan_enable_reject
jrpan_enable_ok:
    push ds""")
    i = s.index("    mov video_seg,0b800h", s.index("    mov ax,9\n    int 10h\n"))
    j = s.index("    call hp_reset", i)
    s = s[:i] + """    mov ax,320
    call jr_page
    or ax,ax
    jnz jrpan_page_ok
    mov al,old_mode
    xor ah,ah
    int 10h
    mov ax,ScratchSel
    or ax,ax
    jz jrpan_enable_reject
    cCall FreeSelector,<ax>
    mov ScratchSel,0
    jmp jrpan_enable_reject
jrpan_page_ok:
    mov video_seg,ax
""" + s[j:]
    s = one(s, "    mov ax,1\nenable_done:", "    mov ax,1\n    jmp short enable_done\njrpan_enable_reject:\n    xor ax,ax\nenable_done:")
    s = one(s, "    pushf\n    cli\n    mov enabled_flag,0\n    call cursor_invalidate", """    cmp enabled_flag,0
    je disable_done
    pushf
    cli
    mov enabled_flag,0
    mov video_seg,0
    call cursor_invalidate""")
    s = one(s, "    mov dx,es:[di+2]\n    call hp_set", """    push ax
    call jr_pan_ready
    or ax,ax
    pop ax
    jnz jrpan_pan_move
    xor ax,ax
    jmp control_done
jrpan_pan_move:
    mov dx,es:[di+2]
    call hp_set""")
    if "0b800h" in s.lower() or "@"+str(ORDINAL) in d:
        raise ValueError("Unexpected renderer aperture or export")
    d = one(d, " CheckCursor @104\n", f" CheckCursor @104\n JrPanReady @{ORDINAL}\n")
    p.write_bytes(s.replace("\n","\r\n").encode("latin1"))
    df.write_bytes(d.replace("\n","\r\n").encode("latin1"))
