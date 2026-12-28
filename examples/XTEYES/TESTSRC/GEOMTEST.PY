#!/usr/bin/env python3
"""Check that the irises can never damage the outline of an eye.

  python3 -B examples/XTEYES/TESTSRC/GEOMTEST.PY

Compiles offset() and Step() out of SOURCE/XTEYES.C on this computer (gcc), reads the
real masks in SOURCE/EYE*.ART, and for each screen width visits every place the iris can
glide through, whatever the pointer does. Then it checks the pupil, the glint and the lids.
"""
import ctypes
import re
import subprocess
import sys
import tempfile
from pathlib import Path

SRC = Path(__file__).resolve().parent.parent / 'SOURCE'
FIELDS = 'colId ew eh tw th tox toy mx my tx ty gap minCw pad sw clipQ topQ clipH'.split()
SLOTS = 'EO LNQ LFQ LNH LFH LNC LFC LAC OD IN0 IN IND PD PS GL GS'.split()


def geometry():
    for line in (SRC/'XTGEOM.H').read_text().splitlines():
        m = re.match(r'\s*\{(.*)\},\s*/\* (\d+) \*/', line)
        if m:
            v = [int(x) for x in m[1].split(',')]
            yield int(m[2]), dict(zip(FIELDS, v)), dict(zip(SLOTS, v[len(FIELDS):]))


def program(folder):
    c = (SRC/'XTEYES.C').read_text().replace('\r\n', '\n')
    code = '#define Abs(v) ((v) < 0 ? -(v) : (v))\n'
    for name in ('offset', 'Step'):
        start = c.index(f'static int {name}(')
        code += c[start+7:c.index('\n}\n', start)+3]
    (Path(folder)/'part.c').write_text(code)
    subprocess.run(['gcc', '-shared', '-fPIC', '-o', f'{folder}/part.so', f'{folder}/part.c'], check=True)
    return ctypes.CDLL(f'{folder}/part.so')


def main():
    failures = 0

    def check(ok, text):
        nonlocal failures
        if not ok:
            failures += 1
            print('FAIL', text)

    with tempfile.TemporaryDirectory() as folder:
        c = program(folder)
        for width, g, slot in geometry():
            art = (SRC/f'EYE{width}.ART').read_text().splitlines()

            def mask(name):
                w, h = (g['ew'], g['eh']) if SLOTS.index(name) < 8 else (g['tw'], g['th'])
                return [[p == '.' for p in row[:w]] for row in art[slot[name]:slot[name]+h]]

            open_eye = mask('EO')
            outside, todo = set(), [(0, 0)]
            while todo:
                x, y = todo.pop()
                if (x, y) not in outside and 0 <= x < g['ew'] and 0 <= y < g['eh'] and open_eye[y][x]:
                    outside.add((x, y))
                    todo += (x+1, y), (x-1, y), (x, y+1), (x, y-1)
            white = {(x, y) for y in range(g['eh']) for x in range(g['ew']) if open_eye[y][x]}-outside
            check(len(white) > g['ew']*g['eh']//2, f'{width}: the outline is not closed')

            tx, ty = g['tx'], g['ty']
            goals = {(c.offset(x, y, tx), c.offset(y, x, ty)) for x in range(-640, 641, 3) for y in range(-200, 201, 3)}
            goals |= {(tx, 0), (-tx, 0), (0, ty), (0, -ty), (0, 0)}        # arrow keys, crossed eyes
            places, todo = set(goals), list(goals)
            while todo:
                a, b = todo.pop()
                for p, q in goals:
                    at = c.Step(a, p, g['mx']), c.Step(b, q, g['my'])
                    if at not in places:
                        places.add(at)
                        todo.append(at)
            bad = [at for at in places if any((g['tox']+at[0]+x, g['toy']+at[1]+y) not in white
                                              for x in range(g['tw']) for y in range(g['th']))]
            check(not bad, f'{width}: the iris tile reaches the outline at {bad[:5]}')

            # The white margin of a tile must be as wide as one step, or a move leaves crumbs.
            rim = mask('OD')
            for y, row in enumerate(rim):
                for x, painted in enumerate(row):
                    if painted:
                        check(g['mx'] <= x < g['tw']-g['mx'] and g['my'] <= y < g['th']-g['my'], f'{width}: margin at {x},{y}')
            iris = mask('IN')
            for pupil, glint in (('PD', 'GL'), ('PS', 'GS')):
                hole, shine = mask(pupil), mask(glint)
                for y in range(g['th']):
                    for x in range(g['tw']):
                        check(hole[y][x] or iris[y][x], f'{width}: {pupil} leaves the iris at {x},{y}')
                        check(not shine[y][x] or not hole[y][x], f'{width}: {glint} leaves the pupil at {x},{y}')

            quarter, closed = (mask('LNQ'), mask('LFQ')), (mask('LNC'), mask('LFC'))
            for name, clip in (('LNQ', 'clipQ'), ('LNH', 'clipH')):
                lid = [y for x, y in white if not mask(name)[y][x]]
                check(max(lid)+1 == g[clip], f'{width}: {clip} is not the end of the lid')
            for part in range(2):
                check(quarter[part][:g['topQ']] == closed[part][:g['topQ']], f'{width}: the lids differ above topQ')
            print(f'{width}: {len(places)} places, travel {tx} by {ty}')
    print('GEOMTEST', 'FAIL' if failures else 'PASS')
    return failures != 0


if __name__ == '__main__':
    sys.exit(main())
