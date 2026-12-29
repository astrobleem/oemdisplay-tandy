#!/usr/bin/env python3
"""Check the swatter pointers in SWATCUR.H, for each screen width and pointer height, idle and down.

CreateCursor takes an AND mask and an XOR mask. AND 1 with XOR 0 leaves the screen alone,
AND 0 with XOR 0 is black, AND 0 with XOR 1 is white. AND 1 with XOR 1 would turn the screen
inside out, and a gray cloth would hide the swatter, so the art must not use it.
"""
import re
from pathlib import Path

TEXT = (Path(__file__).resolve().parent/'SWATCUR.H').read_bytes().decode('ascii')
SIZE = 32


def art(name, tall):
    body = re.search(name+r'\[3\]\[2\]\[%d\] = \{(.*?)\n\};' % tall, TEXT.replace('\r', ''), re.S)[1]
    words = [int(v, 16) for v in re.findall(r'0x([0-9A-F]{8})UL', body)]
    assert len(words) == 3*2*tall, (name, len(words))
    return [[words[(s*2+d)*tall:(s*2+d+1)*tall] for d in (0, 1)] for s in (0, 1, 2)]


def check(tall, tag):
    HOT_Y = int(re.search(r'#define SWAT_HOT_Y%s (\d+)' % tag, TEXT)[1])
    HOT_X = [int(v) for v in re.search(r'swatHotX%s\[3\] = \{([^}]*)\}' % tag, TEXT)[1].split(',')]
    keep, flip = art('swatAnd'+tag, tall), art('swatXor'+tag, tall)
    for s in range(3):
        for d in range(2):
            where = (('160', '320', '640')[s], ('idle', 'down')[d])
            a = [[keep[s][d][y] >> (31-x) & 1 for x in range(SIZE)] for y in range(tall)]
            b = [[flip[s][d][y] >> (31-x) & 1 for x in range(SIZE)] for y in range(tall)]
            for y in range(tall):
                for x in range(SIZE):
                    assert not (a[y][x] and b[y][x]), (where, 'turns the screen inside out', x, y)
                    if not b[y][x]:
                        continue
                    # White needs black around it, or it vanishes on a white cloth.
                    for i, j in ((x-1, y), (x+1, y), (x, y-1), (x, y+1)):
                        if 0 <= i < SIZE and 0 <= j < tall:
                            assert not a[j][i], (where, 'white without an outline', x, y)
            assert not a[HOT_Y][HOT_X[s]], (where, 'the hot spot is not on the swatter')
            assert any(map(any, b)), (where, 'no white')
            assert not all(a[tall-1]), (where, 'the handle does not reach the bottom row')
        assert keep[s][0] != keep[s][1], 'idle and down look the same'
    return f'PASS six pointers of 32x{tall}, black and white with an outline, hot spots {HOT_X} at row {HOT_Y}'


if __name__ == '__main__':
    print(check(32, ''))
    print(check(16, '16'))
