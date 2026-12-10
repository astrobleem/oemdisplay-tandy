"""Original optional 7, 9, 10 and 11-row ANSI System faces for Windows XT.

Run through HOST.PY. These faces are separate from the released families
and from TSUI7, which is a dialog font. No installed font is read.
"""
import argparse
from pathlib import Path

import BUILD as ne
from GLYPHS import G

# The seven-row design keeps the cap baseline and descender separate.
# Compact W/M are drawn explicitly rather than squeezed from the 8-row
# originals. Preserve the distinction between narrow I, i and l.
SEVEN = {
    'M': '#...#/##.##/#.#.#/#...#/#...#/#...#/.....',
    'W': '#...#/#...#/#...#/#.#.#/##.##/.#.#./.....',
    'm': '...../...../##.#./#.#.#/#.#.#/#.#.#/.....',
    'w': '...../...../#...#/#...#/#.#.#/.#.#./.....',
    'I': '###/.#./.#./.#./.#./###/...',
    'J': '..##/...#/...#/...#/#..#/.##./....',
    '0': '.###./#...#/#..##/##..#/#...#/.###./.....',
    '8': '.###./#...#/.###./#...#/#...#/.###./.....',
    'e': '...../.###./#...#/#####/#..../.####/.....',
}
# Refine the wide letters independently of the historic 12-row shape.
# Extended forms continue to use the project's original glyph set.
WIDE = {
    'M': '#.....#/##...##/#.#.#.#/#..#..#/#.....#/#.....#/#.....#/.......',
    'W': '#.....#/#.....#/#.....#/#..#..#/#.#.#.#/##...##/.#...#./.......',
    'm': '......./......./##..##./#.#.#.#/#.#.#.#/#.#.#.#/#.#.#.#/.......',
    'w': '......./......./#.....#/#.....#/#..#..#/#.#.#.#/.##.##./.......',
}
# Keep top/baseline/descender anchored. Insert vertical-stroke rows
# below the accents or around the waist, not below the shared baseline.
ROW_MAP = {
    9: (0, 1, 2, 2, 3, 4, 5, 6, 7),
    10: (0, 1, 1, 2, 3, 4, 4, 5, 6, 7),
    11: (0, 1, 1, 2, 3, 4, 4, 5, 5, 6, 7),
}
HEIGHTS = (7, 9, 10, 11)


def original(char):
    return G.get(char, G['□'])


def trim(rows):
    inks = [x for row in rows for x, c in enumerate(row) if c == '#']
    if not inks:
        return [row[:1] for row in rows]
    return [row[min(inks):max(inks) + 1] for row in rows]


def width(char, height):
    if char in (' ', '\xa0'):
        return 3 if height == 7 else 4
    if char and char in 'MWmw':
        return 7 if height == 7 else 9
    ink = len(trim(original(char))[0])
    return min(12, max(2, ink + (1 if height == 7 or ink < 3 else 2)))


def narrow_rows(rows):
    # Remove one interior row, retaining dots, top and baseline; prefer
    # a redundant vertical-stem row, including the middle of tall stems.
    def change(a, b):
        return sum(x != y for x, y in zip(a, b))
    i = min(range(2, 6), key=lambda y: (
        change(rows[y], rows[y-1]) + change(rows[y], rows[y+1])
        - change(rows[y-1], rows[y+1]), abs(y-3)))
    return rows[:i] + rows[i+1:]


def draw(char, advance, height, _fixed=False):
    if height == 7 and char in SEVEN:
        rows = SEVEN[char].split('/')
    else:
        rows = WIDE[char].split('/') if char in WIDE else original(char)
        rows = narrow_rows(rows) if height == 7 else [rows[y] for y in ROW_MAP[height]]
    rows = trim(rows)
    target = min(advance - 1, len(rows[0]))
    left = (advance - target) // 2
    finish = advance - left - target
    return [[0] * left + [int(row[min(len(row)-1, (2*x+1)*len(row)//(2*target))] == '#')
                          for x in range(target)] + [0] * finish for row in rows]


def contract(height):
    widths = [width(ne.decode_code(code, 0), height) for code in range(32, 256)]
    # Average ASCII alphanumeric advance, rounded down like surrounding
    # boot System faces; maximum comes directly from the exported table.
    alnum = [width(c, height) for c in 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789']
    return dict(type=0, points=round(height*72/40), vert_res=40, horiz_res=48,
                ascent=height-1, internal=0 if height == 7 else height-8,
                external=0, italic=0, underline=0, strikeout=0, weight=700,
                charset=0, pix_width=0, height=height, pitch_family=0x21,
                avg_width=sum(alnum)//len(alnum), max_width=max(widths),
                first=32, last=255, default=0x80-32, widths=widths,
                face='System', **{'break': 0})


def build(height):
    old = ne.glyph
    ne.glyph = draw
    try:
        raw, _ = ne.fnt(contract(height))
    finally:
        ne.glyph = old
    return ne.fon(raw, 'FONTS', 27, f'XT Pixels {height}-row proportional System')


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--out', type=Path, required=True)
    args = p.parse_args()
    args.out.mkdir(parents=True, exist_ok=False)
    for height in HEIGHTS:
        (args.out/f'UI{height}SYS.FON').write_bytes(build(height))


if __name__ == '__main__':
    main()
