#!/usr/bin/env python3
"""Turn a text drawing into a sixteen-color Windows 3.0 bitmap (or back).

  python3 -B tools/EXLAB/MKBMP.PY DUCK.ART DUCK.BMP [--preview OUT.PNG] [--aspect 160|320|640]

Every line is one row; all rows have the same width. 0-F are the standard
colors (see MKICON.PY). '.' is written as the --back color (default F).
--mask OUT.BMP also writes a two-color mask: white where the drawing has '.'.
--mono OUT.BMP also writes the drawing in two colors: black for 0, white for the rest.
"""
from pathlib import Path
import argparse
import importlib.machinery
import struct

RGB = importlib.machinery.SourceFileLoader('mkicon', str(Path(__file__).with_name('MKICON.PY'))).load_module().RGB


def bmp(rows, bits):
    w, h = len(rows[0]), len(rows)
    pal = RGB if bits == 4 else [RGB[0], RGB[15]]
    data = b''
    for r in reversed(rows):
        if bits == 4:
            r = r+[0]*(w % 2)
            line = bytes(r[i] << 4 | r[i+1] for i in range(0, len(r), 2))
        else:
            r = [1 if c else 0 for c in r]+[0]*(-w % 8)
            line = bytes(int(''.join(map(str, r[i:i+8])), 2) for i in range(0, len(r), 8))
        data += line+b'\0'*(-len(line) % 4)
    table = b''.join(struct.pack('BBBB', b, g, r, 0) for r, g, b in pal)
    off = 14+40+len(table)
    return struct.pack('<2sIHHI', b'BM', off+len(data), 0, 0, off)+struct.pack('<IiiHHIIiiII', 40, w, h, 1, bits, 0, len(data), 0, 0, 0, 0)+table+data


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('art', type=Path)
    p.add_argument('bmp', type=Path)
    p.add_argument('--back', default='F')
    p.add_argument('--mask', type=Path)
    p.add_argument('--mono', type=Path)
    p.add_argument('--preview', type=Path)
    p.add_argument('--aspect', type=int, default=320, choices=(160, 320, 640))
    a = p.parse_args()
    lines = [x for x in a.art.read_text().replace('\r', '').split('\n') if x.strip() and not x.startswith(';')]
    if len({len(x) for x in lines}) != 1 or any(set(x.upper())-set('.0123456789ABCDEF') for x in lines):
        raise SystemExit(f'{a.art}: rows must have one width and use only . and 0-F; widths {sorted({len(x) for x in lines})}')
    back = int(a.back, 16)
    rows = [[back if c == '.' else int(c, 16) for c in x.upper()] for x in lines]
    a.bmp.write_bytes(bmp(rows, 4))
    if a.mask:
        a.mask.write_bytes(bmp([[15 if c == '.' else 0 for c in x] for x in lines], 1))
    if a.mono:
        a.mono.write_bytes(bmp(rows, 1))
    if a.preview:
        from PIL import Image
        im = Image.new('RGB', (len(rows[0]), len(rows)))
        im.putdata([RGB[c] for r in rows for c in r])
        sx, sy = {160: (12, 6), 320: (6, 6), 640: (4, 8)}[a.aspect]
        im.resize((im.width*sx, im.height*sy), Image.NEAREST).save(a.preview)
    print(a.bmp, len(rows[0]), 'x', len(rows))


if __name__ == '__main__':
    main()
