"""Use the rasterizer's authoritative clip if fine text bounds are unknown."""
from pathlib import Path

SIGNED_OPAQUE = """    text_pointer optr,<size RECT>,restore
    ; GDI may provide an opaque RECT partly offscreen. get_clip intersects
    ; its signed endpoints against the already validated in-screen clip.
    mov ax,es:[di].left
    cmp ax,es:[di].right
    text_require jle,restore
    mov ax,es:[di].top
    cmp ax,es:[di].bottom
    text_require jle,restore
"""

CLIP_FALLBACK = """ nonempty:
    if extended
    test opts,not (ETO_OPAQUE_FILL+ETO_OPAQUE_CLIP)
    text_require jz,restore
    endif
    ; The stock rasterizer always calls get_clip before painting a positive
    ; run. Unsupported fine glyph bounds do not invalidate that hard clip.
    ; Snapshot it first. The checks below still tighten it when proven safe.
    text_rectangle clip,restore
    mov ax,es:[di].top
    mov rowfirst,ax
    mov ax,es:[di].bottom
    mov rowlast,ax
    mov ax,es:[di].left
    shr ax,1
    shr ax,1
    shr ax,1
    mov colfirst,ax
    mov ax,es:[di].right
    add ax,7
    shr ax,1
    shr ax,1
    shr ax,1
    mov collast,ax
    mov dirty,2
"""

def transform(raw):
    text = raw.decode("latin1").replace("\r\n", "\n")
    anchors = (
        ("    text_rectangle optr,restore\n    cmp si,es:[di].top\n", SIGNED_OPAQUE + "    cmp si,es:[di].top\n"),
        (" nonempty:\n    ; Positive strings", CLIP_FALLBACK + "    ; Positive strings"),
    )
    for before, after in anchors:
        if text.count(before) != 1:
            raise ValueError("Fixed text clip anchor changed: " + before.splitlines()[0])
        text = text.replace(before, after)
    return text.replace("\n", "\r\n").encode("latin1")


def port(renderer, mode):
    if mode == "320x200x16":
        p = Path(renderer) / "EGA/TSOFT.ASM"
        p.write_bytes(transform(p.read_bytes()))
