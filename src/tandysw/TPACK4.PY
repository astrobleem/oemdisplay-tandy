"""Packed CGA 2bpp conversion for Tandy's fixed 320x200 four-color mode."""
from pathlib import Path

LEGACY = """    mov bl,[si]
    mov bh,[si+40]
    rept 2
      xor al,al
      rept 4
        shl bh,1
        rcl al,1
        shl bl,1
        rcl al,1
      endm
      stosb
    endm
"""


def spread(n):
    return sum(((n >> i) & 1) << (2*i) for i in range(4))


def transform(raw):
    s = raw.decode("latin1").replace("\r\n", "\n")
    anchor = "public FlushShadow,FlushRows\n"
    if s.count(LEGACY) != 4 or s.count(anchor) != 1 or "TFast2Group" in s:
        raise ValueError("Expected all four exact CGA packed conversion sites")
    code = ["; Convert the low two logical planes to two physical CGA bytes.",
            "TFast2Group proc near", "    push cx", "    push dx", "    mov cl,4",
            "    mov dl,[si]", "    mov dh,[si+40]", "    xor bh,bh"]
    for high in (True, False):
        for reg, out in (("dl", "al"), ("dh", "ah")):
            code += [f"    mov bl,{reg}",
                     "    shr bl,cl" if high else "    and bl,0Fh",
                     f"    mov {out},cs:TFast2Spread[bx]"]
        code += ["    shl ah,1", "    or al,ah", "    stosb"]
    code += ["    pop dx", "    pop cx", "    ret", "TFast2Group endp",
             "TFast2Spread label byte",
             "    db " + ",".join(f"0{spread(i):02X}h" for i in range(16)), ""]
    s = s.replace(LEGACY, "    call TFast2Group\n")
    return s.replace(anchor, "\n".join(code) + anchor).replace("\n", "\r\n").encode("latin1")


def port(renderer, mode):
    if mode != "320x200x4":
        raise ValueError("Only fixed packed CGA 320x200x4 is supported")
    p = Path(renderer) / "EGA/TSOFT.ASM"
    p.write_bytes(transform(p.read_bytes()))
