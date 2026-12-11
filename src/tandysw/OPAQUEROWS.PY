"""Opt-in port of the live driver's clipped empty-glyph repaint.

Apply after adapter staging to fixed TR5-backed 200-line renderers. This only
limits the existing FlushRows presentation; RExtTextOut still draws, and all
other cases take the original path. It doesn't alter the adapter's mode,
palette, memory, cursor, or Windows switching behavior.
"""
from pathlib import Path


def dos(text):
    return text.replace("\n", "\r\n").encode("ascii")


LOCALS = dos("    localW rowfirst\n    localW rowlast\ncBegin\n")
EXTENDED = dos("TExtTextOut_render:\n    text_bounds 1,opaquerect,options\n")
CALL = dos("    cCall RExtTextOut,<dst,x,y,clip,string,count,font,mode,xform,dxs,opaquerect,options>\n")
GUARD = dos("""    pushf
    push ax
    push di
    push es
    ; The raster renderer intersects the opaque rectangle with the
    ; proven screen clip before painting even when the inputs are
    ; signed, off screen, or reversed. Mirror only those row bounds.
    ; Leave drawing untouched and retain the fallback for other calls.
    cmp dirty,1
    text_require je,opaque_rows_end
    cmp count,0
    text_require je,opaque_rows_end
    test options,not (ETO_OPAQUE_FILL+ETO_OPAQUE_CLIP)
    text_require jz,opaque_rows_end
    test options,ETO_OPAQUE_FILL
    text_require jnz,opaque_rows_end
    text_rectangle clip,opaque_rows_end
    mov ax,es:[di].left
    mov clipleft,ax
    mov ax,es:[di].right
    mov clipright,ax
    mov ax,es:[di].top
    mov rowfirst,ax
    mov ax,es:[di].bottom
    mov rowlast,ax
    text_pointer opaquerect,<size RECT>,opaque_rows_end
    ; The original min_ax/max_ax use 16-bit subtraction followed by
    ; CWD. If that subtraction would overflow, signed CMP would not
    ; yield the same result. Keep the full copy for that input.
    mov ax,clipleft
    sub ax,es:[di].left
    jo opaque_rows_end
    mov ax,clipright
    sub ax,es:[di].right
    jo opaque_rows_end
    mov ax,rowfirst
    sub ax,es:[di].top
    jo opaque_rows_end
    mov ax,rowlast
    sub ax,es:[di].bottom
    jo opaque_rows_end
    mov ax,es:[di].top
    cmp ax,rowfirst
    jle opaque_keep_top
    mov rowfirst,ax
opaque_keep_top:
    mov ax,es:[di].bottom
    cmp ax,rowlast
    jge opaque_keep_bottom
    mov rowlast,ax
opaque_keep_bottom:
    mov dirty,2
opaque_rows_end:
    pop es
    pop di
    pop ax
    popf
""")
EXTRA_LOCALS = LOCALS.replace(b"cBegin", dos("    localW clipleft\n    localW clipright") + b"\r\ncBegin")


def transform(source):
    if b"\n" in source.replace(b"\r\n", b""):
        raise ValueError("Expected DOS CRLF assembly")
    requirements = ("text_require macro condition,failed", "text_pointer macro pointer,span,failed",
                    "text_rectangle macro pointer,failed", ".errnz ETO_OPAQUE_FILL-2",
                    ".errnz ETO_OPAQUE_CLIP-4", "    call FlushRows")
    if any(dos(anchor + "\n") not in source for anchor in requirements):
        raise ValueError("Missing checked rectangle and row-flush contracts")
    if b"opaque_rows_end" in source:
        raise ValueError("Duplicate opaque-row port")
    start, end = dos("cProc TExtTextOut,<FAR,PUBLIC,WIN,PASCAL>,<si,di>\n"), dos("TExtTextOut_done:\ncEnd\n")
    if source.count(start) != 1 or source.count(end) != 1:
        raise ValueError("Unrecognized TExtTextOut")
    first = source.index(start)
    last = source.index(end, first)
    region = source[first:last]
    if region.count(LOCALS) != 1 or region.count(EXTENDED + CALL) != 1:
        raise ValueError("Unrecognized TExtTextOut locals or renderer")
    region = region.replace(LOCALS, EXTRA_LOCALS).replace(EXTENDED + CALL, EXTENDED + GUARD + CALL)
    return source[:first] + region + source[last:]


def port(renderer):
    path = Path(renderer) / "EGA" / "TSOFT.ASM"
    path.write_bytes(transform(path.read_bytes()))
