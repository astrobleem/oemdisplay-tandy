#!/usr/bin/env python3
"""Draw everything in Fly Swat: the picture sheets, SHEET.H and the swatter pointers.

  python3 -B examples/SWAT/ART.PY [--preview PREVIEW.PNG]

Needs Pillow and cairocffi. Shapes are given once, in 320-wide pixels, and painted for each
screen width with that screen's own colors. Most sprites have a white background, because the
program puts them on the table with SRCAND: white lets the cloth through. BITE is the opposite,
white on black for SRCPAINT: it turns a piece of food into plate.
"""
import argparse
import importlib.machinery
import math
from pathlib import Path

import cairocffi as cairo

HERE = Path(__file__).resolve().parent
TOOLS = HERE.parents[1]/'tools'/'EXLAB'
bmp = importlib.machinery.SourceFileLoader('mkbmp', str(TOOLS/'MKBMP.PY')).load_module().bmp

# Two characters make a checkerboard of two colors.
INKS = {
    'B': dict(line='0', white='F', bun='E6', bundark='6', lettuce='A', cheese='E', tomato='C', patty='40', sesame='F',
              flesh='C', seed='0', rind='2', rindlight='A', icing='DF', icingdark='D', cup='B', cupline='3', cherry='C',
              wing='7', body='0', eye='C', house='8', green='A', blue='9', beeA='E', beeB='0', gutA='A', gutB='2'),
    'C': dict(line='0', white='F', bun='DF', bundark='D', lettuce='B', cheese='F', tomato='D', patty='0', sesame='F',
              flesh='D', seed='0', rind='B', rindlight='F', icing='DF', icingdark='D', cup='B', cupline='0', cherry='D',
              wing='BF', body='0', eye='D', house='0', green='B', blue='D', beeA='F', beeB='0', gutA='B', gutB='0'),
    'D': dict(line='0', white='F', bun='CF', bundark='C', lettuce='A', cheese='F', tomato='C', patty='0', sesame='F',
              flesh='C', seed='F', rind='A', rindlight='F', icing='CF', icingdark='C', cup='F', cupline='0', cherry='C',
              wing='0F', body='0', eye='C', house='0', green='A', blue='CF', beeA='F', beeB='0', gutA='A', gutB='0'),
}
INKS['A'] = INKS['B']
WIDTH = {'A': .5, 'B': 1, 'C': 1, 'D': 2}

SIT = ["....0....0...0..",
       ".....0...0..0...",
       "..wwww00.000....",
       ".0wwaaa0000ee...",
       ".0aaaaaa0000ee0.",
       "0aaaaaaa00000000",
       "0aaaaaaa00000000",
       ".0aaaaaa0000ee0.",
       ".0wwaaa0000ee...",
       "..wwww00.000....",
       ".....0...0..0...",
       "....0....0...0.."]
FLY = ["...0000.........",
       "..0wwww0........",
       "...0wwww0.......",
       "....0wwww00.....",
       ".000.0ww000ee...",
       "0aaa000000000ee.",
       "0aaa000000000ee.",
       ".000.0ww000ee...",
       "....0wwww00.....",
       "...0wwww0.......",
       "..0wwww0........",
       "...0000........."]
SIT160 = ["..0.0.0.", "...00.0.", ".ww0.0..", "0waa00e.", "0aaa000e", "aaaa0000", "aaaa0000", "0aaa000e", "0waa00e.", ".ww0.0..", "...00.0.", "..0.0.0."]
FLY160 = [".00.....", "0ww0....", ".0ww0...", "..0ww0..", "00.0000e", "aa00000e", "aa00000e", "00.0000e", "..0ww0..", ".0ww0...", "0ww0....", ".00....."]


def fly(rows, kind, ink, wide):
    out = []
    for y, row in enumerate(rows):
        line = ''
        for x, p in enumerate(row):
            name = {'.': 'white', '0': 'body', 'w': 'wing', 'e': 'eye', 'a': kind}[p]
            if name == 'bee':
                name = 'beeB' if (x//(1 if wide == .5 else 2)) & 1 else 'beeA'
            # A greenbottle shines. That also tells it from a housefly in black and white.
            if name == 'green' and (rows is SIT and y == 4 and x < 6 or rows is FLY and y == 5):
                name = 'white'
            for k in range(2 if wide == 2 else 1):
                c = ink[name]
                line += c[(x*(2 if wide == 2 else 1)+k+y) % len(c)]
        out.append(line)
    return out


class Paint:
    """Hard-edged shapes; each material becomes a color or a checkerboard afterwards."""

    def __init__(self, w, h, wide, ground='white'):
        self.w, self.h = round(w*wide), h
        self.s = cairo.ImageSurface(cairo.FORMAT_RGB24, self.w, h)
        self.c = cairo.Context(self.s)
        self.c.set_antialias(cairo.ANTIALIAS_NONE)
        self.names = []
        self.wide = wide
        self.ink(ground)
        self.c.paint()
        self.c.scale(wide, 1)

    def ink(self, name):
        if name not in self.names:
            self.names.append(name)
        self.c.set_source_rgb((self.names.index(name)+1)*8/255, 0, 0)

    def shape(self, name, path, line=2):
        c = self.c
        if line:
            c.new_path()
            path(c)
            self.ink('line')
            c.save()
            c.identity_matrix()
            c.set_line_width(line)
            c.set_line_join(cairo.LINE_JOIN_ROUND)
            c.stroke()
            c.restore()
        c.new_path()
        path(c)
        self.ink(name)
        c.fill()

    def ball(self, name, x, y, rx, ry, a=0, b=2*math.pi, line=2):
        def path(c):
            c.save()
            c.translate(x, y)
            c.scale(rx, ry)
            c.arc(0, 0, 1, a, b)
            c.close_path()
            c.restore()
        self.shape(name, path, line)

    def poly(self, name, points, line=2):
        def path(c):
            c.move_to(*points[0])
            for p in points[1:]:
                c.line_to(*p)
            c.close_path()
        self.shape(name, path, line)

    def rows(self, ink):
        self.s.flush()
        data, stride = bytes(self.s.get_data()), self.s.get_stride()
        out = []
        for y in range(self.h):
            line = ''
            for x in range(self.w):
                c = ink[self.names[round(data[y*stride+x*4+2]/8)-1]]
                line += c[(x+y) % len(c)]
            out.append(line)
        return out


FOOD_W, FOOD_H = 56, 32


def burger(p):
    p.poly('bundark', [(9, 24), (47, 24), (46, 29), (43, 31), (13, 31), (10, 29)])
    p.poly('patty', [(7, 20), (49, 20), (50, 22), (48, 25), (8, 25), (6, 22)])
    p.poly('cheese', [(8, 17), (48, 17), (49, 19), (42, 20), (37, 24), (31, 20), (20, 20), (15, 23), (11, 20), (7, 19)])
    p.poly('tomato', [(9, 14), (47, 14), (48, 17), (8, 17)])
    p.poly('lettuce', [(4, 15)]+[(4+i*4, 13 if i % 2 else 16) for i in range(1, 12)]+[(52, 15), (49, 11), (7, 11)])
    p.ball('bun', 28, 12, 21, 11, math.pi, 2*math.pi)
    for x, y in ((18, 6), (25, 3), (33, 3), (39, 7), (29, 7)):
        p.ball('sesame', x, y, 1.6, 1, line=0)


def melon(p):
    p.ball('rind', 28, 4, 27, 26, 0, math.pi)
    p.ball('rindlight', 28, 4, 23.5, 22.5, 0, math.pi, line=0)
    p.ball('flesh', 28, 4, 21.5, 20.5, 0, math.pi, line=0)
    for x, y in ((14, 9), (22, 8), (31, 9), (41, 8), (18, 15), (27, 15), (36, 15), (24, 20), (32, 20)):
        p.ball('seed', x, y, 1.1, 1.3, line=0)


def cupcake(p):
    p.poly('cup', [(13, 19), (43, 19), (39, 31), (17, 31)])
    for x in (18, 23, 28, 33, 38):
        p.poly('cupline', [(x, 20), (x+1.5, 20), (28+(x-28)*.8+1, 30), (28+(x-28)*.8, 30)], line=0)
    p.ball('icing', 28, 17, 19, 5)
    p.ball('icing', 28, 12.5, 14, 4.5)
    p.ball('icing', 28, 8.5, 9, 3.5)
    p.ball('cherry', 28, 3.5, 4, 3)
    p.ball('white', 27, 2.6, 1, .8, line=0)


def bite(p):
    for i in range(9):
        a = i*2*math.pi/9
        p.ball('white', 16+10*math.cos(a), 10+5*math.sin(a), 5.4, 4.4, line=0)
    p.ball('white', 16, 10, 10, 6, line=0)


def splat(p):
    for i, (r, d) in enumerate(((11, 2.4), (7, 2), (12, 1.6), (8, 2.6), (11, 2), (7, 1.6), (12, 2.4), (8, 2))):
        a = i*math.pi/4+.3
        x, y = 14+r*math.cos(a), 9+r*.62*math.sin(a)
        p.poly('gutB', [(14-2*math.sin(a), 9+2*math.cos(a)), (x, y), (14+2*math.sin(a), 9-2*math.cos(a))], line=0)
        p.ball('gutB', x, y, d, d*.8, line=0)
    p.ball('gutB', 14, 9, 7, 5, line=0)
    p.ball('gutA', 13.5, 8.5, 5, 3.4, line=0)
    p.poly('body', [(10, 9), (17, 7), (18, 9), (11, 11)], line=0)
    p.ball('eye', 18.5, 8, 1.5, 1.3, line=0)


def sheet(key):
    ink, wide = INKS[key], WIDTH[key]
    cells = []
    for kind in ('house', 'green', 'blue', 'bee'):
        for name, rows in (('SIT', SIT160 if wide == .5 else SIT), ('FLY', FLY160 if wide == .5 else FLY)):
            right = fly(rows, kind, ink, wide)
            cells += [(f'{kind}_{name}_R', right), (f'{kind}_{name}_L', [r[::-1] for r in right])]
    for name, w, h, draw in (('SPLAT', 28, 18, splat), ('BURGER', FOOD_W, FOOD_H, burger), ('MELON', FOOD_W, FOOD_H, melon),
                             ('CUPCAKE', FOOD_W, FOOD_H, cupcake)):
        p = Paint(w, h, wide)
        draw(p)
        cells.append((name, p.rows(ink)))
    p = Paint(32, 20, wide, 'line')
    bite(p)
    cells.append(('BITE', p.rows(ink)))
    # The flies share two rows; the big pictures stand below them.
    places, x, y = [], 0, 0
    limit = round(8*18*wide)
    height = {}
    for i, (name, rows) in enumerate(cells):
        w, h = len(rows[0]), len(rows)
        if i == 8 or i == 16:
            x, y = 0, y+13
        if x and x+w > max(limit, round(240*wide)):
            x, y = 0, y+max(height.values())+1
        places.append((name.upper(), x, y, w, h, rows))
        height[i] = h
        x += w+1
    W, H = max(p[1]+p[3] for p in places), max(p[2]+p[4] for p in places)
    grid = [[15]*W for _ in range(H)]
    for _, x, y, w, h, rows in places:
        for j, r in enumerate(rows):
            for i, c in enumerate(r):
                grid[y+j][x+i] = int(c, 16)
    return places, grid


# ---- the swatter: black outline, white mesh -----------------------------------------
# Windows 3.0's Tandy and CGA drivers have pointers of 32x16 pixels, others have 32x32.

def pointer(wide, down, tall=32):
    """Rows of '.', '0' (black) and 'F' (white) for one screen width and pointer height."""
    n = 32
    g = [['.']*n for _ in range(tall)]
    if tall == 32:
        left, top, right, bottom = (2, 2, 15, 15) if down else (1, 0, 16, 17)
        x0, y0, x1, y1, thick = 13, 14, min(30, 30/wide), 31, (2.3, 1.2)
    else:
        right = 12 if wide == 2 else 15
        left, top, right, bottom = (1, 1, right-1, 10) if down else (0, 0, right, 11)
        x0, y0, x1, y1, thick = right-2, 9, (15.5 if wide == 2 else 31 if wide == 1 else 40), 15.5, (1.9, .9)

    def put(x, y, c):
        if 0 <= x < n and 0 <= y < tall:
            g[y][x] = c
    steps = 60
    for c, r in zip('0F', thick):                           # the handle
        for i in range(steps+1):
            x, y = x0+i*(x1-x0)/steps, y0+i*(y1-y0)/steps    # steeper where 32 pixels are short
            for yy in range(tall):
                for xx in range(n):
                    if abs((xx+.5)/wide-x)+abs(yy+.5-y) < r:
                        put(xx, yy, c)
    for yy in range(tall):
        for xx in range(n):
            x, y = (xx+.5)/wide, yy+.5
            if not (left <= x < right and top <= y < bottom):
                continue
            corner = min(x-left, right-x)+min(y-top, bottom-y)
            if corner < 2:
                continue
            edge = min(x-left, right-x) < max(1, 1/wide) or min(y-top, bottom-y) < 1 or corner < 3
            hole = (int(y-top) % 3 == 2) and (int((x-left)/max(1, 1/wide)) % 3 == 2)
            put(xx, yy, '0' if edge or hole else 'F')
    white = [(x, y) for y in range(tall) for x in range(n) if g[y][x] == 'F']
    for x, y in white:                                      # no gap in the outline
        for i, j in ((x-1, y), (x+1, y), (x, y-1), (x, y+1)):
            if 0 <= i < n and 0 <= j < tall and g[j][i] == '.':
                g[j][i] = '0'
    return [''.join(r) for r in g]


def pointers():
    out = ['/* Fly swatter pointers for CreateCursor. Generated by ART.PY: a black outline and a white mesh,',
           ' * so it shows on every background. Bit 31 is the left pixel. AND 1 with XOR 0 keeps the',
           ' * screen, AND 0 with XOR 0 is black and AND 0 with XOR 1 is white. First index: 160, 320 or',
           ' * 640 screen; second: idle, down. The first set is for pointers of 32x32 pixels, the second',
           ' * for the 32x16 pixels of the Tandy and CGA drivers. */']
    sets = []
    for tall, tag, hx, hy in ((32, '', '4, 8, 16', 8), (16, '16', '4, 7, 12', 5)):
        out += [f'#define SWAT_HOT_Y{tag} {hy}', f'static const int swatHotX{tag}[3] = {{{hx}}};']
        art = [[pointer(w, d, tall) for d in (0, 1)] for w in (.5, 1, 2)]
        sets.append(art)
        for name, bit in (('swatAnd', lambda c: c == '.'), ('swatXor', lambda c: c == 'F')):
            out.append(f'static const unsigned long {name}{tag}[3][2][{tall}] = {{')
            for screen in art:
                out.append('  {')
                for rows in screen:
                    words = [f'0x{int("".join("1" if bit(c) else "0" for c in r), 2):08X}UL' for r in rows]
                    out.append('    {'+',\n     '.join(', '.join(words[i:i+6]) for i in range(0, tall, 6))+'},')
                out.append('  },')
            out.append('};')
    (HERE/'SWATCUR.H').write_bytes(('\n'.join(out)+'\n').replace('\n', '\r\n').encode())
    return sets


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument('--preview', type=Path)
    a = a.parse_args()
    out = ['/* Generated by ART.PY: x, y, width and height of every sprite in the sheets. */']
    grids = {}
    for key, table in (('A', 'cellsA'), ('B', 'cellsB'), ('C', None), ('D', 'cellsD')):
        places, grids[key] = sheet(key)
        (HERE/f'SHEET{key}.BMP').write_bytes(bmp(grids[key], 4))
        if key == 'A':
            out += [f'#define CELL_{p[0]} {i}' for i, p in enumerate(places)]+[f'#define NCELLS {len(places)}']
        if table:
            out += [f'static const int {table}[NCELLS][4] = {{']+[f'    {{{p[1]}, {p[2]}, {p[3]}, {p[4]}}},' for p in places]+['};']
    (HERE/'SHEET.H').write_bytes(('\n'.join(out)+'\n').replace('\n', '\r\n').encode())
    art = pointers()
    if a.preview:
        from PIL import Image
        rgb = importlib.machinery.SourceFileLoader('mkicon', str(TOOLS/'MKICON.PY')).load_module().RGB
        im = Image.new('RGB', (1000, 1500), (90, 140, 90))
        y = 4
        for key, g in grids.items():
            t = Image.new('RGB', (len(g[0]), len(g)))
            t.putdata([rgb[c] for r in g for c in r])
            t = t.resize((round(t.width*4/WIDTH[key]), t.height*4), 0)
            im.paste(t, (4, y))
            y += t.height+6
        x = 4
        for w, screen in list(zip((.5, 1, 2), art[0]))+list(zip((.5, 1, 2), art[1])):
            for rows in screen:
                t = Image.new('RGB', (32, len(rows)))
                t.putdata([{'.': (90, 140, 90), '0': (0, 0, 0), 'F': (255, 255, 255)}[c] for r in rows for c in r])
                t = t.resize((round(32*4/w), 4*len(rows)), 0)
                im.paste(t, (x, y))
                x += t.width+6
                if x > 800:
                    x, y = 4, y+134
        im.save(a.preview)


if __name__ == '__main__':
    main()
