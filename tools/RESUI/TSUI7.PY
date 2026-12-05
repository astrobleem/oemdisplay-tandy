"""A seven-row, compact, proportional Tandy dialog face from the owned UI6 grid."""
from pathlib import Path
import importlib.machinery as M
import sys

UI6 = M.SourceFileLoader("tsui7_ui6", str(Path(__file__).with_name("UI6.PY"))).load_module()
B = UI6.B

def drawing(char, width, height, fixed=False):
    rows = UI6.drawing(char, width, 6, fixed)
    # Keep tiny punctuation and the dot on i/j intact. Where a letter
    # needs one extra row, extend a stem rather than a junction.
    row = 3 if char and char.isalnum() else next((i for i, r in enumerate(rows) if not any(r)), 3)
    if char in ("i", "j"):
        row = 3
    return rows[:row] + [rows[row]] + rows[row:]

def build():
    old = B.glyph
    B.glyph = drawing
    widths = [UI6.width(B.decode_code(c, 0)) for c in range(32, 256)]
    contract = dict(type=0, points=13, vert_res=40, horiz_res=48, ascent=7,
                    internal=0, external=0, italic=0, underline=0, strikeout=0,
                    weight=700, charset=0, pix_width=0, height=7, pitch_family=0x21,
                    avg_width=4, max_width=6, first=32, last=255, default=31,
                    widths=widths, face="Tandy Dialog", **{"break": 0})
    try:
        font, _ = B.fnt(contract)
    finally:
        B.glyph = old
    return B.fon(font, "TSUI7", 27, "Tandy seven-row proportional dialog font")

if __name__ == "__main__":
    Path(sys.argv[1]).write_bytes(build())
