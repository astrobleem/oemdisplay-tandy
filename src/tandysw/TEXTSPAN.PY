"""Narrow fixed Tandy text presentation after the qualified GDI bounds stage."""
from pathlib import Path

# Zero characters can only draw an ExtTextOut opaque rectangle. Validate both
# rectangles before reading; the renderer clips the opaque rectangle to clip.
OPAQUE = """    cmp count,0
    text_require je,nonempty
    if extended
    test opts,not (ETO_OPAQUE_FILL+ETO_OPAQUE_CLIP)
    text_require jz,restore
    test opts,ETO_OPAQUE_FILL
    text_require jnz,nonpainting
    text_rectangle clip,restore
    mov si,es:[di].top
    mov dx,es:[di].bottom
    mov bx,es:[di].left
    mov cx,es:[di].right
    text_rectangle optr,restore
    cmp si,es:[di].top
    jge fill_top
    mov si,es:[di].top
 fill_top:
    cmp dx,es:[di].bottom
    jle fill_bottom
    mov dx,es:[di].bottom
 fill_bottom:
    cmp bx,es:[di].left
    jge fill_left
    mov bx,es:[di].left
 fill_left:
    cmp cx,es:[di].right
    jle fill_right
    mov cx,es:[di].right
 fill_right:
    cmp si,dx
    jge nonpainting
    cmp bx,cx
    jge nonpainting
    jmp tight_store
    endif
 nonpainting:
    mov dirty,0
    jmp restore
 nonempty:
"""

# Typical transparent one-glyph typing. For other cases retain the original
# bounds, not a guessed extent. Match the renderer's fixed/proportional choice,
# reject malformed ranges and bound width before the addition.
GLYPH = """    cmp count,1
    text_require je,tight_done
    if extended
    cmp opts,0
    text_require je,tight_done
    les di,dxs
    mov ax,es
    or ax,di
    text_require jz,tight_done
    endif
    les di,mode
    cmp word ptr es:[di].bkMode,TRANSPARENT
    text_require je,tight_done
    mov ax,es:[di].CharExtra
    or ax,es:[di].TBreakExtra
    or ax,es:[di].BreakExtra
    or ax,es:[di].BreakRem
    text_require jz,tight_done
    mov bx,x
    cmp bx,SCREEN_WIDTH
    text_require jb,tight_done
    les di,font
    mov cx,es:fsPixWidth
    or cx,cx
    jnz tight_width
    mov ah,es:fsLastChar
    sub ah,es:fsFirstChar
    text_require jnc,tight_done
    les di,string
    mov al,es:[di]
    les di,font
    sub al,es:fsFirstChar
    cmp al,ah
    jbe tight_char
    mov al,es:fsDefaultChar
    cmp al,ah
    text_require jbe,tight_done
 tight_char:
    xor ah,ah
    mov di,ax
    shl di,1
    shl di,1
    mov cx,word ptr es:fsCharOffset[di]
 tight_width:
    cmp cx,SCREEN_WIDTH
    text_require jbe,tight_done
    add cx,bx
    cmp cx,SCREEN_WIDTH
    jbe tight_right
    mov cx,SCREEN_WIDTH
 tight_right:
    shr bx,1
    shr bx,1
    shr bx,1
    add cx,7
    shr cx,1
    shr cx,1
    shr cx,1
    cmp bx,colfirst
    jbe tight_left
    mov colfirst,bx
 tight_left:
    cmp cx,collast
    jae tight_done
    mov collast,cx
 tight_done:
    jmp tight_rows
 tight_store:
    shr bx,1
    shr bx,1
    shr bx,1
    add cx,7
    shr cx,1
    shr cx,1
    shr cx,1
    mov colfirst,bx
    mov collast,cx
 tight_rows:
"""


def transform(raw):
    if b"\n" in raw.replace(b"\r\n", b""):
        raise ValueError("Expected staged DOS source with CRLF")
    t = raw.decode("latin1").replace("\r\n", "\n")
    pairs = (
        ("local finished,restore,top_kept,bottom_kept,widths_checked\n",
         "local finished,restore,top_kept,bottom_kept,widths_checked\n"
         "local nonempty,nonpainting,fill_top,fill_bottom,fill_left,fill_right\n"
         "local tight_width,tight_char,tight_right,tight_left,tight_done,tight_store,tight_rows\n"),
        ("    cmp count,0\n    text_require jg,finished\n    push ax\n",
         "    cmp count,0\n    text_require jge,finished\n    push ax\n"),
        ("    push es\n    ; Positive strings must not wrap their segment.",
         "    push es\n" + OPAQUE + "    ; Positive strings must not wrap their segment."),
        (" bottom_kept:\n    endif\n    mov rowfirst,si\n",
         " bottom_kept:\n    endif\n" + GLYPH + "    mov rowfirst,si\n"),
    )
    for before, after in pairs:
        if t.count(before) != 1:
            raise ValueError("Text presentation anchor changed: " + before.splitlines()[0])
        t = t.replace(before, after)
    return t.replace("\n", "\r\n").encode("latin1")


def port(renderer, mode):
    if mode in ("320x200x16", "160x200x16", "320x200x4"):
        path = Path(renderer) / "EGA/TSOFT.ASM"
        path.write_bytes(transform(path.read_bytes()))
