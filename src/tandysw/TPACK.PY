#!/usr/bin/env python3
"""Pack fixed four-plane shadow pixels for the normal Tandy build."""
from pathlib import Path
import re

PLANE_BYTES = {"320x200x16": 40, "160x200x16": 20}
LOOP = re.compile(
    r"    mov ah,\[si\]\n    mov bl,\[si\+(\d+)\]\n"
    r"    mov bh,\[si\+(\d+)\]\n    mov dh,\[si\+(\d+)\]\n"
    r"    rept 4\n(?:(?!    endm\n).)*?\n      stosb\n    endm\n", re.S)


def spread(n):
    """Pack four bits into four 1-bit Tandy nibbles, left pixel first."""
    return ((n & 8) << 1) | ((n & 4) >> 2) | ((n & 2) << 11) | ((n & 1) << 8)


def converter(plane_bytes=40):
    out = [
        "; Four plane bytes -> eight packed pixels, one 32-byte LUT.",
        "; DS:SI source and ES:DI output match the replaced inline loops.",
        "; Clobbers AX/BX and flags; leaves CX intact and advances DI by four.",
        "TFastGroup proc near",
        "    push cx",
        "    mov cl,4",
    ]
    for high in (True, False):
        for i, off in enumerate((3*plane_bytes, 0, plane_bytes, 2*plane_bytes)):
            addr = f"[si+{off}]" if off else "[si]"
            if i:
                out.append("    shl ax,1")
            out += [f"    mov bl,{addr}", "    xor bh,bh"]
            out.append("    shr bl,cl" if high else "    and bl,0Fh")
            out += ["    shl bx,1", f"    {'or' if i else 'mov'} ax,cs:TFastSpread[bx]"]
        out.append("    stosw")
    out += ["    pop cx", "    ret", "TFastGroup endp", "TFastSpread label word"]
    for n in range(0, 16, 4):
        out.append("    dw " + ",".join(f"0{spread(i):04X}h" for i in range(n, n + 4)))
    return "\n".join(out) + "\n\n"


def transform(raw, plane_bytes=40):
    if plane_bytes not in PLANE_BYTES.values():
        raise ValueError("Unsupported fixed four-plane stride")
    offsets = tuple(str(i*plane_bytes) for i in (1,2,3))
    t = raw.decode("latin1").replace("\r\n", "\n")
    anchor = "public FlushShadow,FlushRows\n"
    matches = list(LOOP.finditer(t))
    if (t.count(anchor) != 1 or t.count("TFastGroup") or "xyc_group:" in t
            or len(matches) != 4 or any(m.groups() != offsets for m in matches)):
        raise ValueError("TPACK requires all four matching fixed four-plane flush loops")
    result = LOOP.sub("    call TFastGroup\n", t)
    return result.replace(anchor, converter(plane_bytes) + anchor).replace("\n", "\r\n").encode("latin1")


def port(renderer, mode):
    if mode in PLANE_BYTES:
        p = Path(renderer) / "EGA/TSOFT.ASM"
        p.write_bytes(transform(p.read_bytes(), PLANE_BYTES[mode]))
