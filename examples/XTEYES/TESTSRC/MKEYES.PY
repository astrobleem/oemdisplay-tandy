#!/usr/bin/env python3
"""Draws the XTEYES art and geometry from shapes in real units.

  python3 -B examples/XTEYES/TESTSRC/MKEYES.PY examples/XTEYES/SOURCE [PREVIEW_DIR]

Every pixel is sampled at its real size: a 160 pixel is 2 units wide, a 320 pixel 1
unit, a 640 pixel 0.5 unit, and every row is 1.2 units tall (a 4:3 screen at 200 lines).
So the eye, the iris and the pupil come out round on the monitor in every mode.

Writes, into the SOURCE folder:
  EYE160.ART, EYE320.ART, EYE640.ART   the 1-bit masks as text ('.' white, '#' black)
  EYE160.BMP, EYE320.BMP, EYE640.BMP   the same masks as one-plane bitmaps
  XTGEOM.H                             sizes, travel limits and slot rows per width
With PREVIEW_DIR, also writes colour previews (x8) of the open, quarter, droop and
closed states, to look at enlarged. The slot order is the one XTEYES.C reads.
"""
import importlib.machinery
import math
import sys
from pathlib import Path

PH = 1.2                 # units per row
EH = 51                  # rows of an eye, every width
SHAPE = 2.4              # outline exponent: 2 is an ellipse, more is squarer
LIDS = {'Q': (-0.52, 0.10), 'H': (-0.10, 0.14), 'C': (0.00, 0.42)}  # centre, arch (x half height)
SLOTS = ['EO', 'LNQ', 'LFQ', 'LNH', 'LFH', 'LNC', 'LFC', 'LAC',
         'OD', 'IN0', 'IN', 'IND', 'PD', 'PS', 'GL', 'GS']
MODES = [
    dict(res=160, pw=2.0, ew=23, gap=5, iw=9, ih=15, pup=(5, 9), spup=(3, 5),
         glint=1, gx=1, mx=2, my=3, colId=101, minCw=100, pad=0, lash=1),
    dict(res=320, pw=1.0, ew=43, gap=10, iw=17, ih=15, pup=(11, 9), spup=(5, 5),
         glint=3, gx=2, mx=3, my=3, colId=102, minCw=0, pad=10, lash=1),
    dict(res=640, pw=0.5, ew=87, gap=20, iw=35, ih=15, pup=(23, 9), spup=(11, 5),
         glint=6, gx=5, mx=6, my=3, colId=103, minCw=0, pad=20, lash=2),
]


def load_mkbmp():
    repo = Path(__file__).resolve().parents[3]
    path = repo / 'tools' / 'EXLAB' / 'MKBMP.PY'
    return importlib.machinery.SourceFileLoader('mkbmp', str(path)).load_module()


class Eye:
    """One screen width: its outline, lids, tile and the masks that paint them."""

    def __init__(self, m):
        self.__dict__.update(m)
        self.cx = self.ew // 2
        self.cy = EH // 2
        self.A = self.ew / 2 * self.pw
        self.B = EH / 2 * PH
        self.tw = self.iw + 2 * self.mx
        self.th = self.ih + 2 * self.my
        self.tcx = self.tw // 2
        self.tcy = self.th // 2
        self.tox = self.cx - self.tcx
        self.toy = self.cy - self.tcy
        self.dither = self.res == 640
        self.inside, self.outline = self.shape()

    def units(self, x, y):
        return (x - self.cx) * self.pw, (y - self.cy) * PH

    def shape(self):
        inside = [[False] * self.ew for _ in range(EH)]
        for y in range(EH):
            for x in range(self.ew):
                X, Y = self.units(x, y)
                r = (abs(X) / self.A) ** SHAPE + (abs(Y) / self.B) ** SHAPE
                inside[y][x] = r <= 1.0
        outline = [[False] * self.ew for _ in range(EH)]
        for y in range(EH):
            for x in range(self.ew):
                if not inside[y][x]:
                    continue
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    nx, ny = x + dx, y + dy
                    if not (0 <= nx < self.ew and 0 <= ny < EH) or not inside[ny][nx]:
                        outline[y][x] = True
        # The top of the outline is heavier: a second row inside the base outline,
        # read from the base (not from its own output), above the middle.
        base = [row[:] for row in outline]
        for y in range(1, EH):
            for x in range(self.ew):
                Y = self.units(x, y)[1]
                if inside[y][x] and base[y - 1][x] and Y < -0.5 * self.B:
                    outline[y][x] = True
        return inside, outline

    def edge(self, name):
        """Lowest row of the lid at each column (the lid covers rows above it)."""
        yc, arch = LIDS[name]
        rows = []
        for x in range(self.ew):
            X, _ = self.units(x, 0)
            k = min(1.0, (X / self.A) ** 2)
            rows.append(round(self.cy + (yc + arch * (1 - k)) * self.B / PH))
        return rows

    def lid(self, name):
        """Lid masks for one state: LN keeps (1) or clears (0); LF fills the lid."""
        edge = self.edge(name)
        LN = [[1] * self.ew for _ in range(EH)]
        LF = [[0] * self.ew for _ in range(EH)]
        for y in range(EH):
            for x in range(self.ew):
                if not self.inside[y][x]:
                    continue
                if y <= edge[x]:
                    LN[y][x] = 0
                if y < edge[x] and not self.outline[y][x]:
                    if self.dither:
                        LF[y][x] = 1 if (x + y) % 2 == 0 else 0
                    else:
                        LF[y][x] = 1
        return LN, LF, max(edge) + 1

    def lashes(self):
        """Three or four short lashes under the closed lid, pointing outward."""
        LA = [[1] * self.ew for _ in range(EH)]
        edge = self.edge('C')
        for f in (-0.66, -0.25, 0.25, 0.66):
            lx = self.cx + round(f * self.ew / 2)
            s = -1 if lx < self.cx else 1
            e = edge[lx]
            for dx, dy in ((0, 1), (s * self.lash, 2), (s * self.lash, 3)):
                x, y = lx + dx, e + dy
                if 0 <= x < self.ew and 0 <= y < EH and self.inside[y][x]:
                    LA[y][x] = 0
        return LA

    def eye_open(self):
        return [[0 if self.outline[y][x] else 1 for x in range(self.ew)] for y in range(EH)]

    def tile(self, small):
        """Iris, rim, pupil and glint of one tile, as masks in tile coordinates."""
        tw, th = self.tw, self.th
        iu = self.iw / 2 * self.pw
        ju = self.ih / 2 * PH
        if small:
            pw_, ph_ = self.spup
        else:
            pw_, ph_ = self.pup
        xp, yp = pw_ / 2 * self.pw, ph_ / 2 * PH
        OD = [[0] * tw for _ in range(th)]
        IN0 = [[1] * tw for _ in range(th)]
        IN = [[0] * tw for _ in range(th)]
        IND = [[0] * tw for _ in range(th)]
        PD = [[1] * tw for _ in range(th)]
        for ty in range(th):
            for tx in range(tw):
                X = (tx - self.tcx) * self.pw
                Y = (ty - self.tcy) * PH
                q = math.hypot(X / iu, Y / ju)
                if q <= 1.0:
                    OD[ty][tx] = 1
                if q <= 1.0 - 1.2 / ju:
                    IN0[ty][tx] = 0
                    IN[ty][tx] = 1
                    IND[ty][tx] = 1 if (tx + ty) % 2 == 0 else 0
                if (X / xp) ** 2 + (Y / yp) ** 2 <= 1.0:
                    PD[ty][tx] = 0
        GL = [[0] * tw for _ in range(th)]
        if small:
            # One pixel in from the corner, so that the glint stays inside the round pupil.
            x0 = self.tcx - pw_ // 2 + (1 if pw_ >= 5 else 0)
            y0, n = self.tcy - ph_ // 2 + 1, max(1, pw_ // 5)
        else:
            x0, y0, n = self.tcx - pw_ // 2 + self.gx, self.tcy - ph_ // 2 + 1, self.glint
        for x in range(x0, x0 + n):
            for y in range(y0, y0 + (1 if small else 2)):
                GL[y][x] = 1
        return OD, IN0, IN, IND, PD, GL


def pad(row, width):
    return row + [1] * (width - len(row))


def sheet_rows(e):
    """All masks of one width, as rows of 0/1 (1 is white), in the SLOTS order."""
    sw = max(e.ew, e.tw)
    LNQ, LFQ, _ = e.lid('Q')
    LNH, LFH, _ = e.lid('H')
    LNC, LFC, _ = e.lid('C')
    OD, IN0, IN, IND, PD, GL = e.tile(False)
    _, _, _, _, PS, GS = e.tile(True)
    eye = [e.eye_open(), LNQ, LFQ, LNH, LFH, LNC, LFC, e.lashes()]
    tiles = [OD, IN0, IN, IND, PD, PS, GL, GS]
    rows = []
    for m in eye:
        rows += [pad(r, sw) for r in m]
    for m in tiles:
        rows += [pad(r, sw) for r in m]
    return rows, sw


def tile_clear(e, ox, oy):
    """True when the tile at origin (ox, oy) lies on inside, non-outline pixels."""
    for y in range(oy, oy + e.th):
        for x in range(ox, ox + e.tw):
            if not (0 <= x < e.ew and 0 <= y < EH) or not e.inside[y][x] or e.outline[y][x]:
                return False
    return True


def travel(e):
    """How far the iris may travel. A pointer can only ask for places in a diamond
    (see offset() in XTEYES.C), and the iris glides between them in steps of the
    margin, so exactly the places on those ways must keep the tile off the outline."""
    best = (0, 0, 0.0)
    for ty in range(1, 14):
        for tx in range(1, 24):
            if all(tile_clear(e, e.tox + a, e.toy + b) for a, b in reach(e.mx, e.my, tx, ty)):
                size = min(tx * e.pw, ty * PH) * 4 + tx * e.pw + ty * PH
                if size > best[2]:
                    best = (tx, ty, size)
    return best[0], best[1]


def step(cur, goal, most):
    return max(cur - most, min(cur + most, goal))


def reach(mx, my, tx, ty):
    """Every place the iris can be: the diamond, and all steps from one place to another."""
    goals = [(a, b) for a in range(-tx, tx + 1) for b in range(-ty, ty + 1)
             if abs(a) * ty + abs(b) * tx <= tx * ty]
    seen, todo = set(goals), list(goals)
    while todo:
        a, b = todo.pop()
        for p, q in goals:
            at = (step(a, p, mx), step(b, q, my))
            if at not in seen:
                seen.add(at)
                todo.append(at)
    return seen


def preview(e, tx, ty, out):
    """Colour frames of the states, composed the way XTEYES.C composes them."""
    from PIL import Image
    white, black, lid = (255, 255, 255), (0, 0, 0), (192, 192, 192)
    rim, iris = (0, 0, 128), (0, 0, 255)
    if e.dither:
        rim, iris, lid = black, white, white
    OD, IN0, IN, IND, PD, GL = e.tile(False)
    tile = [[white] * e.tw for _ in range(e.th)]
    for y in range(e.th):
        for x in range(e.tw):
            c = rim if OD[y][x] else white
            if not IN0[y][x]:
                c = black
            if IN[y][x]:
                c = iris
            if e.dither and IN[y][x]:
                c = white if IND[y][x] else black
            if not PD[y][x]:
                c = black
            if GL[y][x]:
                c = white
            tile[y][x] = c
    base = e.eye_open()
    frames = []
    for state in ('open', 'Q', 'H', 'C'):
        img = [[black if base[y][x] == 0 else white for x in range(e.ew)] for y in range(EH)]
        clip, oy = 0, e.toy
        ox = e.tox + tx
        if state != 'open':
            LN, LF, clip = e.lid({'Q': 'Q', 'H': 'H', 'C': 'C'}[state])
            for y in range(EH):
                for x in range(e.ew):
                    if LN[y][x] == 0 and e.inside[y][x]:
                        img[y][x] = black
                    if LF[y][x]:
                        img[y][x] = lid
            ox = e.tox
        if state == 'open':
            ox, oy = e.tox + tx // 2, e.toy - ty // 2
        elif state == 'Q':
            ox, oy = e.tox, e.toy
        elif state == 'H':
            ox, oy = e.tox, e.toy + ty
        if state != 'C':
            for y in range(e.th):
                for x in range(e.tw):
                    if oy + y >= clip and 0 <= ox + x < e.ew and 0 <= oy + y < EH:
                        img[oy + y][ox + x] = tile[y][x]
        else:
            LA = e.lashes()
            for y in range(EH):
                for x in range(e.ew):
                    if LA[y][x] == 0:
                        img[y][x] = black
        frames.append(img)
    sx, sy = max(1, round(e.pw * 8)), 10
    gap = 3
    W = len(frames) * (e.ew + gap)
    canvas = Image.new('RGB', (W * sx, EH * sy), (200, 200, 200))
    for k, img in enumerate(frames):
        for y in range(EH):
            for x in range(e.ew):
                px = (k * (e.ew + gap) + x) * sx
                canvas.paste(img[y][x], (px, y * sy, px + sx, y * sy + sy))
    canvas.save(out)


def main():
    src = Path(sys.argv[1]).resolve()
    prev = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else None
    mkbmp = load_mkbmp()
    geom = []
    for m in MODES:
        e = Eye(m)
        rows, sw = sheet_rows(e)
        tx, ty = travel(e)
        clipQ = e.lid('Q')[2]
        clipH = e.lid('H')[2]
        art = ''.join(''.join('.' if v else '#' for v in r) + '\n' for r in rows)
        (src / f"EYE{e.res}.ART").write_text(art, encoding='latin-1')
        (src / f"EYE{e.res}.BMP").write_bytes(mkbmp.bmp(rows, 1))
        slot = [k * EH for k in range(8)] + [8 * EH + k * e.th for k in range(8)]
        geom.append((e, sw, tx, ty, clipQ, clipH, slot))
        if prev:
            preview(e, tx, ty, prev / f"STATES{e.res}.PNG")
    lines = ['/* Generated by TESTSRC/MKEYES.PY: sizes, travel and sheet rows per screen width.',
             ' * Field order: colId, ew, eh, tw, th, tox, toy, mx, my, tx, ty, gap, minCw, pad,',
             ' * sw, clipQ, topQ, clipH, slot[16] (rows of the sheet, slots as named in XTEYES.C). */',
             'typedef struct {',
             '    int colId, ew, eh, tw, th, tox, toy, mx, my, tx, ty, gap, minCw, pad;',
             '    int sw, clipQ, topQ, clipH, slot[16];',
             '} XGEOM;',
             '',
             'static const XGEOM geom[3] = {']
    for e, sw, tx, ty, cq, ch, slot in geom:
        vals = [e.colId, e.ew, EH, e.tw, e.th, e.tox, e.toy, e.mx, e.my, tx, ty, e.gap,
                e.minCw, e.pad, sw, cq, min(e.edge('Q')), ch] + slot
        lines.append('    {' + ', '.join(str(v) for v in vals) + '},  /* %d */' % e.res)
    lines += ['};',
              '#define SL_EO 0', '#define SL_LNQ 1', '#define SL_LFQ 2', '#define SL_LNH 3',
              '#define SL_LFH 4', '#define SL_LNC 5', '#define SL_LFC 6', '#define SL_LAC 7',
              '#define SL_OD 8', '#define SL_IN0 9', '#define SL_IN 10', '#define SL_IND 11',
              '#define SL_PD 12', '#define SL_PS 13', '#define SL_GL 14', '#define SL_GS 15',
              '']
    (src / 'XTGEOM.H').write_text('\n'.join(lines), encoding='latin-1')
    for e, sw, tx, ty, cq, ch, slot in geom:
        rows_total = 8 * EH + 8 * e.th
        print(f"{e.res}: eye {e.ew}x{EH}, tile {e.tw}x{e.th}, travel +-{tx} x +-{ty}, "
              f"sheet {sw}x{rows_total}, lid clip Q {cq} H {ch}")


if __name__ == '__main__':
    main()
