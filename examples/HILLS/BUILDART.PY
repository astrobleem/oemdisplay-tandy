"""Regenerates every wallpaper picture for HILLS from code (Pillow only).

Run from this folder:  python3 -B BUILDART.PY
It writes the 23 new BMP files and SCENES.PNG, a contact sheet with each picture at its
true 4:3 shape. HILL160.BMP and HILL320.BMP are protected: they are checked, never rewritten.
Scenes are drawn in physical units (4 wide by 3 high) so round things stay round in every
mode; a 16-colour map is shared by the 160 and 320 modes, and every other mode has its own map.
"""
import math
import random
import struct
from pathlib import Path
from PIL import Image, ImageDraw

P = Path(__file__).resolve().parent

# Palette indices (Tandy 16-colour RGBI): 0 black ... 15 white.
K, NV, GN, TL, MR, PU, BR, LG, GY, BL, LM, AQ, RD, FU, YL, WH = range(16)

def bump(u, c, w):
    return math.exp(-((u - c) / w) ** 2)

def seg_hit(u, v, ax, ay, bx, by, w0, w1):
    dx, dy = bx - ax, by - ay
    t = ((u - ax) * dx + (v - ay) * dy) / (dx * dx + dy * dy)
    if t < 0 or t > 1:
        return False
    px, py = ax + t * dx, ay + t * dy
    half = (w0 + (w1 - w0) * t) / 2
    return (u - px) ** 2 + (v - py) ** 2 <= half * half

def disc(u, v, cx, cy, r):
    return (u - cx) ** 2 + (v - cy) ** 2 <= r * r

def ell(u, v, cx, cy, rx, ry):
    return ((u - cx) / rx) ** 2 + ((v - cy) / ry) ** 2 <= 1

def tri(u, v, apex_u, apex_v, base_v, half_w):
    # filled isosceles triangle standing on base_v
    if apex_v <= v <= base_v:
        return abs(u - apex_u) <= half_w * (v - apex_v) / (base_v - apex_v)
    return False

def bands(v, edges, dw, pre='s'):
    # Flat sky bands; across each edge a ramped dither (no hard stripes).
    i = 0
    while i < len(edges) and v >= edges[i]:
        i += 1
    for j, e in enumerate(edges):
        if e - dw <= v < e + dw:
            t = (v - (e - dw)) / (2 * dw)
            return ('mix', '%s%d' % (pre, j), '%s%d' % (pre, j + 1), min(1.0, max(0.0, t)))
    return '%s%d' % (pre, i)

def furrow(v, near):
    # ploughed rows that thin toward the horizon: a perspective cue
    sp = 0.050 + 0.060 * (v - near)
    return ((v - near) / sp) % 1.0 < 0.34

# ---------------- DUSK ----------------
def far_dusk(u):
    return 1.72 + 0.05 * math.sin(2.1 * u + 0.4) + 0.03 * math.sin(5.3 * u)

def mid_dusk(u):
    return 1.98 - 0.17 * bump(u, 2.3, 0.9) + 0.035 * math.sin(3.3 * u + 1.0)

def near_dusk(u):
    return 2.30 + 0.07 * math.sin(1.7 * u + 1.0) - 0.05 * bump(u, 3.3, 0.5)

def tree_dusk(u, v):
    # lumpy round canopy with a trunk, standing on the middle ridge
    cx, base = 1.52, mid_dusk(1.52)
    if disc(u, v, cx, base - 0.22, 0.12) or disc(u, v, cx - 0.07, base - 0.16, 0.08) \
            or disc(u, v, cx + 0.07, base - 0.17, 0.08):
        return True
    return 1.505 <= u <= 1.535 and base - 0.12 <= v <= base

def dusk(u, v, x, y):
    hb = mid_dusk(2.16)
    if v >= near_dusk(u):
        if seg_hit(u, v, 2.16, hb, 1.00, 2.95, 0.16, 0.04):
            return 'shadow'
        if seg_hit(u, v, 1.52, mid_dusk(1.52) - 0.12, 0.30, 2.95, 0.12, 0.03):
            return 'shadow'
        if furrow(v, near_dusk(u)):
            return 'furrow'
        return 'near'
    if 2.04 <= u <= 2.28 and hb - 0.20 <= v <= hb:
        if 2.12 <= u <= 2.20 and hb - 0.14 <= v <= hb - 0.07:
            return 'lit'
        return 'house'
    if tri(u, v, 2.16, hb - 0.36, hb - 0.20, 0.15):
        return 'roof'
    sb = mid_dusk(2.40)
    if 2.36 <= u <= 2.44 and sb - 0.34 <= v <= sb:
        return 'house'
    if tree_dusk(u, v):
        return 'tree'
    if v >= mid_dusk(u):
        if v < mid_dusk(u) + 0.03 and u > 2.4:
            return 'rim'
        return 'mid'
    if v >= far_dusk(u):
        return 'far_rim' if v < far_dusk(u) + 0.02 else 'far'
    if disc(u, v, 3.05, 1.58, 0.24):
        return 'sun'
    if u > 2.2 and ell(u, v, 3.00, 0.74, 0.90, 0.045):
        return 'cloud_lo' if v > 0.76 else 'cloud'
    if u > 2.5 and ell(u, v, 3.45, 0.52, 0.40, 0.03):
        return 'cloud'
    if u > 2.2 and ell(u, v, 3.00, 0.74, 0.91, 0.06):
        return 'cloud_ol'
    if u > 2.5 and ell(u, v, 3.45, 0.52, 0.41, 0.045):
        return 'cloud_ol'
    return bands(v, [0.35, 0.75, 1.05, 1.32], 0.13)

DUSK = {
 '16': dict(s0=NV, s1=PU, s2=RD, s3=FU, s4=YL, sun=WH, cloud=RD, cloud_ol=MR, cloud_lo=MR,
            far=PU, far_rim=FU, mid=MR, rim=BR, house=K, roof=K, lit=YL, tree=K,
            shadow=MR, near=BR, furrow=MR),
 'c320': dict(s0=K, s1=FU, s2=FU, s3=FU, s4=AQ, sun=WH, cloud=WH, cloud_ol=K, cloud_lo=FU,
              far=K, far_rim=WH, mid=FU, rim=WH, house=K, roof=K, lit=WH, tree=K,
              shadow=K, near=AQ, furrow=('d', AQ, K, 0.5)),
 'c640': dict(s0=K, s1=RD, s2=RD, s3=RD, s4=RD, sun=WH, cloud=WH, cloud_ol=K, cloud_lo=RD,
              far=K, far_rim=WH, mid=RD, rim=WH, house=K, roof=K, lit=WH, tree=K,
              shadow=K, near=LM, furrow=('d', LM, K, 0.5)),
 # Two colors: black sky, white sun, outlined clouds; the land carries the only pattern.
 'k640': dict(s0=K, s1=K, s2=K, s3=K, s4=K, sun=WH, cloud=K, cloud_ol=WH, cloud_lo=K,
              far=K, far_rim=WH, mid=K, rim=WH, house=K, roof=K, lit=WH, tree=K,
              shadow=('h', K, WH, 4), near=WH, furrow=('h', WH, K, 4)),
}

# ---------------- NIGHT ----------------
def night_stars():
    # Fixed star field: the same stars in every mode, none over the calm top-left corner.
    rnd = random.Random(7)
    out = []
    for _ in range(52):
        u, v, r = rnd.uniform(0, 4), rnd.uniform(0.06, 1.25), rnd.random()
        if not (u < 1.7 and v < 0.95) and not disc(u, v, 2.95, 0.52, 0.30):
            out.append((u, v, r))
    return out

NIGHT_STARS = night_stars()

def near_night(u):
    return 2.30 + 0.05 * math.sin(1.4 * u + 2.0)

# Light strokes on the still water under the moon: (u0, u1, v), hand placed.
NIGHT_REFLECT = [(2.78, 3.12, 2.44), (2.66, 2.94, 2.58), (2.96, 3.30, 2.66), (2.70, 2.86, 2.76),
                 (3.04, 3.20, 2.86), (2.84, 3.02, 2.94), (2.62, 2.74, 2.90), (3.12, 3.26, 2.52)]
CABIN_N = 3.10          # a small cabin among the pines, one lit window

def mid_night(u):
    return 2.02 - 0.20 * bump(u, 1.9, 0.9) + 0.03 * math.sin(3.7 * u + 2.0)

def far_night(u):
    return 1.72 + 0.04 * math.sin(2.6 * u + 0.3) + 0.02 * math.sin(6.1 * u)

def night(u, v, x, y):
    if v >= near_night(u):
        for (ru0, ru1, rv) in NIGHT_REFLECT:
            if ru0 <= u <= ru1 and abs(v - rv) <= 0.012:
                return 'reflect'
        return 'near'
    for px in (3.36, 3.60, 3.84):
        base = mid_night(px)
        if tri(u, v, px, base - 0.34, base, 0.075):
            return 'pine'
    cb = mid_night(CABIN_N)
    if CABIN_N - 0.10 <= u <= CABIN_N + 0.10 and cb - 0.14 <= v <= cb:
        if CABIN_N - 0.02 <= u <= CABIN_N + 0.03 and cb - 0.10 <= v <= cb - 0.05:
            return 'lit'
        return 'house'
    if tri(u, v, CABIN_N, cb - 0.27, cb - 0.14, 0.13):
        return 'house'
    if v >= mid_night(u):
        if v < mid_night(u) + 0.03 and u > 2.4:
            return 'rim'
        return 'mid'
    if v >= far_night(u):
        cb = far_night(1.42)
        if 1.34 <= u <= 1.50 and cb - 0.14 <= v <= cb:
            if 1.38 <= u <= 1.46 and cb - 0.10 <= v <= cb - 0.05:
                return 'lit'
            return 'house'
        if tri(u, v, 1.42, cb - 0.28, cb - 0.14, 0.10):
            return 'house'
        return 'far'
    if disc(u, v, 2.95, 0.52, 0.16):
        if disc(u, v, 2.90, 0.48, 0.035) or disc(u, v, 3.00, 0.58, 0.025):
            return 'crater'
        return 'moon'
    if disc(u, v, 2.95, 0.52, 0.27):
        return 'halo'
    for (su, sv, sr) in NIGHT_STARS:
        if sr < 0.30:
            rad, role = 0.032, 'star'
        elif sr < 0.65:
            rad, role = 0.022, 'star_d'
        else:
            rad, role = 0.011, 'star_t'
        if (u - su) ** 2 + (v - sv) ** 2 <= rad * rad:
            return role
    return bands(v, [0.50, 1.30], 0.12, 's')

NIGHT = {
 '16': dict(s0=K, s1=NV, s2=BL, moon=WH, crater=LG, halo=('d', NV, BL, 0.4),
            star=WH, star_d=LG, star_t=BL, far=NV, mid=K, rim=BL, house=K, lit=YL, pine=K,
            near=NV, reflect=AQ),
 'c320': dict(s0=K, s1=K, s2=AQ, moon=WH, crater=AQ, halo=('d', K, AQ, 0.4),
              star=WH, star_d=AQ, star_t=AQ, far=K, mid=K, rim=AQ, house=K, lit=WH, pine=K,
              near=K, reflect=AQ),
 'c640': dict(s0=K, s1=K, s2=('d', K, LM, 0.5), moon=WH, crater=LM, halo=('d', K, LM, 0.3),
              star=WH, star_d=LM, star_t=LM, far=K, mid=K, rim=LM, house=K, lit=RD, pine=K,
              near=K, reflect=LM),
 'k640': dict(s0=K, s1=K, s2=K, moon=WH, crater=K, halo=('d', K, WH, 0.25),
              star=WH, star_d=WH, star_t=WH, far=K, mid=K, rim=WH, house=K, lit=WH, pine=K,
              near=K, reflect=WH),
}
for _m in NIGHT.values():
    _m.setdefault('s0_s1', ('d', K, NV, 0.5))

# ---------------- WINTER (SNOW) ----------------
def far_snow(u):
    return 1.66 + 0.05 * math.sin(1.8 * u + 0.7) + 0.03 * math.sin(4.7 * u)

def mid_snow(u):
    return 1.88 - 0.14 * bump(u, 1.2, 0.9) + 0.05 * math.sin(2.6 * u + 0.2)

def near_snow(u):
    return 2.36 + 0.05 * math.sin(2.1 * u + 2.5)

CABIN_X = 2.46
# About forty flakes, placed by hand (irregular, no grid). Each is one pixel in the sky.
FLAKES = [(0.15, 0.20), (0.40, 0.72), (0.62, 0.38), (0.88, 0.95), (1.05, 0.15), (1.22, 0.58),
          (1.47, 0.30), (1.62, 1.02), (1.90, 0.12), (1.78, 0.80), (0.30, 1.18), (0.74, 1.30),
          (1.36, 1.25), (2.02, 0.52), (2.20, 0.30), (2.38, 0.92), (2.10, 1.18), (2.66, 0.18),
          (2.96, 0.40), (2.82, 1.05), (3.12, 0.18), (3.30, 0.92), (3.56, 0.34), (3.74, 0.66),
          (3.92, 0.12), (3.86, 1.02), (3.50, 1.20), (2.62, 1.26), (0.52, 0.12), (1.02, 0.46),
          (1.70, 0.46), (2.28, 0.72), (3.02, 0.78), (3.22, 1.22), (0.06, 0.66), (0.92, 0.80),
          (1.40, 0.96), (2.56, 0.56), (3.66, 0.90), (3.98, 0.42), (1.84, 1.22)]
# A fence of six posts running from the front into the distance, with two rails: (u, base, height).
POSTS = [(0.28, 2.90, 0.26), (0.50, 2.80, 0.23), (0.72, 2.72, 0.20), (0.92, 2.65, 0.18),
         (1.12, 2.59, 0.16), (1.30, 2.54, 0.14)]
# Footprints in a loose line from the front edge to the cabin door (u, v).
PRINTS = [(2.92, 2.96), (2.84, 2.85), (2.82, 2.74), (2.74, 2.63), (2.70, 2.52), (2.64, 2.41),
          (2.60, 2.30), (2.54, 2.19), (2.48, 2.08), (2.44, 1.99)]

def far_back_snow(u):
    # the farther ridge, paler and lower than the nearer one
    return 1.52 + 0.04 * math.sin(1.5 * u + 1.0) + 0.02 * math.sin(4.1 * u)

def fence(u, v):
    for (pu, pv, ph) in POSTS:
        if abs(u - pu) <= 0.018 and pv - ph <= v <= pv:
            return True
    for i in range(len(POSTS) - 1):
        (u0, v0, h0), (u1, v1, h1) = POSTS[i], POSTS[i + 1]
        if u0 <= u <= u1:
            t = (u - u0) / (u1 - u0)
            for frac in (0.80, 0.45):
                yt = (v0 - h0 * frac) + t * ((v1 - h1 * frac) - (v0 - h0 * frac))
                if abs(v - yt) <= 0.012:
                    return True
    return False

def bare_tree(u, v):
    segs = [((3.42, near_snow(3.42) + 0.02), (3.44, 1.40), 0.05, 0.03),
            ((3.44, 1.80), (3.20, 1.50), 0.03, 0.02),
            ((3.44, 1.70), (3.66, 1.36), 0.03, 0.02),
            ((3.44, 1.50), (3.56, 1.12), 0.03, 0.02),
            ((3.44, 1.52), (3.30, 1.20), 0.03, 0.02),
            ((3.30, 1.50), (3.16, 1.46), 0.025, 0.02),
            ((3.66, 1.36), (3.80, 1.30), 0.025, 0.02)]
    for (a, b, w0, w1) in segs:
        if seg_hit(u, v, a[0], a[1], b[0], b[1], w0, w1):
            return True
    return False

def snow(u, v, x, y):
    cab = mid_snow(CABIN_X)
    for (pu, pv) in PRINTS:
        if ell(u, v, pu, pv, 0.020, 0.014):
            return 'track'
    if v >= near_snow(u):
        if bare_tree(u, v):
            return 'bark'
        if fence(u, v):
            return 'post'
        if seg_hit(u, v, 3.42, 2.40, 3.02, 2.46, 0.035, 0.02):
            return 'shadow'
        return 'near'
    if bare_tree(u, v):
        return 'bark'
    if CABIN_X - 0.22 <= u <= CABIN_X + 0.22 and cab - 0.30 <= v <= cab:
        if CABIN_X + 0.05 <= u <= CABIN_X + 0.14 and cab - 0.19 <= v <= cab - 0.10:
            return 'lit'
        if CABIN_X - 0.06 <= u <= CABIN_X + 0.00 and cab - 0.14 <= v <= cab:
            return 'bark'
        return 'wall'
    if tri(u, v, CABIN_X, cab - 0.46, cab - 0.28, 0.27):
        return 'snow' if v < cab - 0.43 else 'roof'
    if CABIN_X + 0.10 <= u <= CABIN_X + 0.16 and cab - 0.56 <= v <= cab - 0.40:
        return 'bark'
    if cab - 0.80 <= v <= cab - 0.56:
        ch = CABIN_X + 0.13 + 0.035 * math.sin(9.0 * (cab - 0.56 - v)) + 0.18 * (cab - 0.56 - v)
        if abs(u - ch) <= 0.05 + 0.05 * (cab - 0.56 - v):
            return ('mix', 'sky', 'smoke', 0.5)
    if v >= mid_snow(u):
        if v < mid_snow(u) + 0.02:
            return 'snow_rim'
        if v < mid_snow(u) + 0.10 and mid_snow(u + 0.05) > mid_snow(u - 0.05) + 0.01:
            return ('mix', 'snow', 'snow_sh', 0.6)
        return 'snow'
    if v >= far_snow(u):
        return 'far_rim' if v < far_snow(u) + 0.02 else 'far'
    if v >= far_back_snow(u):
        return 'far_back_rim' if v < far_back_snow(u) + 0.02 else 'far_back'
    for (fu, fv) in FLAKES:
        if (u - fu) ** 2 + (v - fv) ** 2 <= 0.012 * 0.012:
            return 'flake'
    if ell(u, v, 3.20, 0.62, 0.52, 0.055) or ell(u, v, 2.55, 0.90, 0.46, 0.05):
        return 'cloud_sh' if v > 0.66 and u < 3.0 else 'cloud'
    if ell(u, v, 3.20, 0.62, 0.52 + 0.0125, 0.055 + 0.015) or \
       ell(u, v, 2.55, 0.90, 0.46 + 0.0125, 0.05 + 0.015):
        return 'cloud_ol'
    return bands(v, [0.45, 0.95], 0.08, 's')

def snow_map(**kw):
    base = dict(s0=BL, s1=AQ, s2=WH, sky=AQ, smoke=LG, far=TL, far_rim=WH, snow=WH, snow_rim=WH,
                snow_sh=AQ, near=WH, track=LG, bark=K, wall=BR, roof=K, lit=YL, flake=WH,
                post=BR, shadow=AQ, far_back=LG, far_back_rim=WH, cloud_ol=K,
                cloud=WH, cloud_sh=LG)
    base.update(kw)
    return base

SNOW = {
 '16': snow_map(),
 'c320': snow_map(s0=AQ, s1=AQ, s2=WH, sky=AQ, smoke=WH, far=('d', K, AQ, 0.5),
                  far_rim=WH, snow_sh=('d', WH, AQ, 0.5), near=WH, track=AQ, bark=K, wall=K,
                  roof=K, lit=FU, flake=WH, cloud=WH, cloud_sh=AQ, snow_rim=WH,
                  post=K, shadow=AQ, far_back=WH, far_back_rim=K, cloud_ol=K),
 'c640': snow_map(s0=WH, s1=WH, s2=WH, sky=WH, smoke=('d', WH, K, 0.5), far=K, far_rim=WH,
                  snow_sh=('d', WH, K, 0.3), near=WH, track=K, bark=K, wall=RD, roof=K, lit=WH,
                  flake=K, cloud=WH, cloud_sh=('d', WH, K, 0.5), cloud_ol=K, snow_rim=WH,
                  post=K, shadow=('d', WH, K, 0.3), far_back=K, far_back_rim=WH),
 # Two colors: white sky and snow, black hills and outlines, one pattern at most in the land.
 'k640': snow_map(s0=WH, s1=WH, s2=WH, sky=WH, smoke=WH, far=K, far_rim=WH, snow_sh=WH,
                  near=WH, track=K, bark=K, wall=K, roof=K, lit=WH, flake=K, cloud=WH,
                  cloud_sh=WH, cloud_ol=K, snow_rim=WH, post=K, shadow=WH, far_back=K,
                  far_back_rim=WH),
}

# ---------------- COAST (round 2: sea to the edges, headland from the right, lighthouse) ----------------
# Geometry is in physical units: u 0..4 across, v 0..3 down. Horizon sits a little above the middle.
HORIZON = 1.30
LIGHT_X = 3.18          # lighthouse axis, on the headland's green dome
LIGHT_H = 0.92          # tower height above its base, then gallery, lamp and roof
CLOUDS_C = [(0.80, 0.50, 0.42, 0.055), (2.40, 0.36, 0.30, 0.040)]
GULLS = [(1.35, 0.80), (1.80, 0.68)]
# Short wave strokes, hand placed (not a grid): (u0, u1, v).
WAVES = [(0.30, 0.52, 2.28), (0.95, 1.12, 2.42), (1.45, 1.66, 2.26), (1.90, 2.08, 2.36),
         (0.52, 0.66, 2.56), (1.22, 1.40, 2.64), (1.70, 1.84, 2.60), (2.10, 2.22, 2.22)]
CRACKS = [((3.30, 2.02), (3.36, 2.34), 0.022), ((3.66, 2.30), (3.60, 2.62), 0.022),
          ((2.98, 2.50), (2.94, 2.80), 0.020)]

def head_top(u):
    # rounded green dome, highest near u = 3.1, sinking into the sea on both sides
    return 1.76 + 0.34 * (u - 3.10) ** 2

def head_left(v):
    # the cliff face leans out in a soft curve as it reaches the water
    t = min(1.0, max(0.0, (v - 1.90) / 1.10))
    return 2.30 + 0.30 * t * t

def beach_top(u):
    # a thin strip of sand at the bottom left that tapers away to the right
    return 2.76 + 0.09 * u + 1.2 * max(0.0, u - 1.9) ** 2

def lighthouse(u, v):
    base = head_top(LIGHT_X) + 0.02
    h = base - v
    du = abs(u - LIGHT_X)
    if h < 0 or h > LIGHT_H + 0.21:
        return None
    if h <= LIGHT_H:
        half = 0.125 - 0.040 * h / LIGHT_H
        if du > half:
            return None
        if du > half - 0.012:
            return 'outline'
        return 'tower_r' if int(h / 0.15) % 2 == 1 else 'tower_w'
    if h <= LIGHT_H + 0.05 and du <= 0.12:
        return 'gallery'
    if h <= LIGHT_H + 0.13 and du <= 0.065:
        return 'lamp'
    if h <= LIGHT_H + 0.21 and du <= 0.09:
        return 'outline'
    return None

def headland(u, v):
    if v - head_top(u) < 0.02 or u - head_left(v) < 0.02:
        return 'edge'
    if v < head_top(u) + 0.035:
        return 'grass_hi'
    if v < head_top(u) + 0.09:
        return 'grass'
    for (a, b, w) in CRACKS:
        if seg_hit(u, v, a[0], a[1], b[0], b[1], w, w):
            return 'crack'
    if u - head_left(v) < 0.10:
        return 'cliff_sh'
    return 'cliff'

def sail_or_hull(u, v):
    if tri(u, v, 0.92, 1.58, 1.84, 0.085):
        return 'sail' if u <= 0.92 else 'sail_sh'
    if 0.84 <= u <= 1.00 and 1.84 <= v <= 1.90:
        return 'hull'
    return None

def sea(u, v, x, y):
    bt = beach_top(u)
    if u < 2.5 and v >= bt:
        return 'beach'
    if u < 2.5 and v >= bt - 0.03:
        return 'foam'
    s = sail_or_hull(u, v)
    if s is not None:
        return s
    if head_left(v) - 0.08 <= u < head_left(v) and v >= head_top(u) + 0.02:
        return 'foam'
    for (u0, u1, wv) in WAVES:
        if u0 <= u <= u1 and abs(v - wv) <= 0.012:
            return 'sea_w'
    return bands(v, [1.46, 2.08], 0.03, 'w')

def sky(u, v, x, y):
    for (cx, cy, rx, ry) in CLOUDS_C:
        if ell(u, v, cx, cy, rx, ry):
            return 'cloud'
        if ell(u, v, cx, cy, rx + 0.014, ry + 0.018):
            return 'cloud_ol'
    for (gx, gy) in GULLS:
        if seg_hit(u, v, gx - 0.08, gy + 0.03, gx, gy - 0.02, 0.03, 0.03) or \
           seg_hit(u, v, gx, gy - 0.02, gx + 0.08, gy + 0.03, 0.03, 0.03):
            return 'gull'
    return bands(v, [0.60], 0.07, 's')

def coast(u, v, x, y):
    lh = lighthouse(u, v)
    if lh is not None:
        return lh
    if v >= head_top(u) and u >= head_left(v):
        return headland(u, v)
    if v >= HORIZON:
        return sea(u, v, x, y)
    return sky(u, v, x, y)

COAST = {
 '16': dict(s0=BL, s1=AQ, cloud=WH, cloud_ol=K, gull=K, w0=NV, w1=TL, w2=AQ, sea_w=TL,
            foam=WH, edge=K, grass_hi=LM, grass=GN, cliff=LG, cliff_sh=GY, crack=K,
            tower_r=RD, tower_w=WH, outline=K, gallery=K, lamp=YL, sail=WH, sail_sh=LG,
            hull=K, beach=YL, beach_sh=BR),
 'c320': dict(s0=AQ, s1=AQ, cloud=WH, cloud_ol=K, gull=K, w0=K, w1=K, w2=AQ, sea_w=K,
              foam=WH, edge=K, grass_hi=K, grass=K, cliff=WH, cliff_sh=FU, crack=K,
              tower_r=FU, tower_w=WH, outline=K, gallery=K, lamp=WH, sail=WH, sail_sh=AQ,
              hull=K, beach=WH, beach_sh=FU),
 'c640': dict(s0=WH, s1=WH, cloud=WH, cloud_ol=K, gull=K, w0=K, w1=K, w2=LM, sea_w=K,
              foam=WH, edge=K, grass_hi=LM, grass=LM, cliff=WH, cliff_sh=K, crack=K,
              tower_r=RD, tower_w=WH, outline=K, gallery=K, lamp=WH, sail=WH, sail_sh=K,
              hull=K, beach=WH, beach_sh=K),
 'k640': dict(s0=WH, s1=WH, cloud=WH, cloud_ol=K, gull=K, w0=K, w1=K, w2=K, sea_w=WH,
              foam=WH, edge=K, grass_hi=K, grass=K, cliff=WH, cliff_sh=K, crack=K,
              tower_r=K, tower_w=WH, outline=K, gallery=K, lamp=WH, sail=WH, sail_sh=WH,
              hull=WH, beach=WH, beach_sh=K),
}

# ---------------- MEADOW (new modes, same layout as HILL160/HILL320) ----------------
def meadow_rear(u):
    return 1.80 + 0.15 * math.sin((80 * u + 20) / 61)

def meadow_main(u):
    X = 80 * u
    return (132 - 31 * math.exp(-((X - 112) / 115) ** 2) + 13 * (X / 320)) * 0.015

def meadow_front(u):
    return (177 + 17 * math.sin((80 * u - 110) / 92)) * 0.015

MEADOW_CLOUDS = []
for _cx, _cy, _s in ((69, 37, .85), (255, 57, .6), (218, 25, .38)):
    for _l, _r, _t, _b in [(-19, 19, 8, 12), (-28, 26, 5, 9), (-22, 21, 1, 6), (-15, 11, -5, 4),
                           (-10, 6, -9, 2), (8, 20, -2, 5)]:
        MEADOW_CLOUDS.append(((_cx + _l * _s) / 80, (_cx + _r * _s) / 80,
                              (_cy + _t * _s) * 0.015, (_cy + _b * _s) * 0.015, False))
    for _l, _r, _t, _b in [(-25, 20, 9, 11), (-17, 26, 7, 9)]:
        MEADOW_CLOUDS.append(((_cx + _l * _s) / 80, (_cx + _r * _s) / 80,
                              (_cy + _t * _s) * 0.015, (_cy + _b * _s) * 0.015, True))

# Sparse grass tufts (a small V each) on the middle hill, placed by a fixed seed, never a grid.
# They bunch toward the front, where the ground is nearer.
_meadow_rnd = random.Random(21)
MEADOW_STROKES = []
while len(MEADOW_STROKES) < 24:
    _su = _meadow_rnd.uniform(0.10, 3.80)
    _lo = meadow_main(_su) + 0.12
    _hi = meadow_front(_su) - 0.05
    if _hi > _lo:
        _t = _meadow_rnd.random() ** 0.7
        MEADOW_STROKES.append((_su, _lo + _t * (_hi - _lo)))

def tuft(u, v, tu, tv):
    return seg_hit(u, v, tu, tv - 0.05, tu + 0.028, tv, 0.012, 0.012) or \
           seg_hit(u, v, tu + 0.028, tv, tu + 0.056, tv - 0.05, 0.012, 0.012)

def meadow(u, v, x, y):
    for (u0, u1, v0, v1, shade) in MEADOW_CLOUDS:
        if u0 <= u <= u1 and v0 <= v <= v1:
            return 'cloud_sh' if shade else 'cloud'
    for (u0, u1, v0, v1, shade) in MEADOW_CLOUDS:
        # one-pixel ring around each cloud: an outline where the sky is white
        if u0 - 0.0125 <= u <= u1 + 0.0125 and v0 - 0.015 <= v <= v1 + 0.015:
            return 'cloud_ol'
    if v >= meadow_front(u):
        if v < meadow_front(u) + 0.075:
            return 'front_rim'
        return 'front'
    if v >= meadow_main(u):
        if v < meadow_main(u) + 0.02:
            return 'edge'          # a crest line, so the white hill still reads against white sky
        for (su, sv) in MEADOW_STROKES:
            if tuft(u, v, su, sv):
                return 'stroke'
        depth = (v - meadow_main(u)) / (3.0 - meadow_main(u))
        if depth > 0.76:
            return 'main_sh2'
        if depth > 0.40:
            return 'main_sh'
        return 'main'
    if v >= meadow_rear(u):
        return 'rear'
    if v > 0.945:
        return ('mix', 'sky', 'haze', min(0.45, (v - 0.945) / 0.85 * 0.45))
    return 'sky'

# Flat areas only; the only dither is the one narrow band where a hill meets the sky or grass.
MEADOW = {
 'c320': dict(sky=AQ, haze=AQ, cloud=WH, cloud_sh=AQ, cloud_ol=K, rear=K, main=WH,
              main_sh=WH, main_sh2=WH, front=K, front_rim=('d', K, WH, 0.5), stroke=K, edge=K),
 'c640': dict(sky=WH, haze=WH, cloud=WH, cloud_sh=K, cloud_ol=K, rear=RD, main=LM,
              main_sh=LM, main_sh2=LM, front=K, front_rim=('d', K, LM, 0.5), stroke=K, edge=K),
 'k640': dict(sky=WH, haze=WH, cloud=WH, cloud_sh=WH, cloud_ol=K, rear=K, main=WH,
              main_sh=WH, main_sh2=WH, front=K, front_rim=WH, stroke=K, edge=K),
}


# ---------------- output: BMP writers and the shared renderer ----------------
PAL = [(0, 0, 0), (0, 0, 170), (0, 170, 0), (0, 170, 170), (170, 0, 0), (170, 0, 170),
       (170, 85, 0), (170, 170, 170), (85, 85, 85), (85, 85, 255), (85, 255, 85),
       (85, 255, 255), (255, 85, 85), (255, 85, 255), (255, 255, 85), (255, 255, 255)]
BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]

def resolve(spec, x, y):
    # A map entry is a palette index, or a pattern: ('d', a, b, t) ordered dither,
    # ('h', a, b, p) horizontal lines every p rows, ('v', a, b, p) vertical lines.
    if isinstance(spec, int):
        return spec
    if spec[0] == 'd':
        return spec[2] if (BAYER[y % 4][x % 4] + 0.5) / 16 < spec[3] else spec[1]
    if spec[0] == 'h':
        return spec[2] if y % spec[3] == 0 else spec[1]
    if spec[0] == 'v':
        return spec[2] if x % spec[3] == 0 else spec[1]
    raise ValueError(spec)

def lookup(mp, role):
    if role in mp:
        return mp[role]
    if '_' in role:
        a, b = role.split('_')
        return ('d', lookup(mp, a), lookup(mp, b), 0.5)
    raise KeyError('role %r missing from a map' % role)

def render(scene, mp, w):
    """Paint one 4:3 scene at w x 200. Physical units: 4 wide by 3 high, so round is round."""
    im = Image.new('P', (w, 200), 0)
    im.putpalette(sum((list(c) for c in PAL), []))
    px = im.load()
    for y in range(200):
        v = (y + 0.5) * 3.0 / 200
        for x in range(w):
            u = (x + 0.5) * 4.0 / w
            role = scene(u, v, x, y)
            if isinstance(role, tuple):
                # ('mix', a, b, t): a ramped dither from role a to role b
                th = (BAYER[y % 4][x % 4] + 0.5) / 16
                role = role[2] if th < role[3] else role[1]
            px[x, y] = resolve(lookup(mp, role), x, y)
    return im

def bmp4_bytes(im):
    # 16-colour Windows BMP: bottom-up rows, DWORD aligned, full RGBI table.
    w, h = im.size
    stride = ((w + 1) // 2 + 3) & ~3
    data = im.tobytes()
    rows = []
    for y in range(h - 1, -1, -1):
        src = data[y * w:(y + 1) * w]
        row = bytes((src[x] << 4) | (src[x + 1] if x + 1 < w else 0) for x in range(0, w, 2))
        rows.append(row + b'\0' * (stride - len(row)))
    body = b''.join(rows)
    offset = 14 + 40 + 64
    head = struct.pack('<2sIHHI', b'BM', offset + len(body), 0, 0, offset)
    info = struct.pack('<IiiHHIIiiII', 40, w, h, 1, 4, 0, len(body), 0, 0, 16, 16)
    table = b''.join(bytes((b, g, r, 0)) for r, g, b in PAL)
    return head + info + table + body

def bmp1_bytes(im):
    # Two-colour Windows BMP: any non-zero index is white, index 0 is black.
    w, h = im.size
    stride = ((w + 31) // 32) * 4
    data = im.tobytes()
    rows = []
    for y in range(h - 1, -1, -1):
        row = bytearray(stride)
        for x in range(w):
            if data[y * w + x]:
                row[x >> 3] |= 0x80 >> (x & 7)
        rows.append(bytes(row))
    body = b''.join(rows)
    offset = 14 + 40 + 8
    head = struct.pack('<2sIHHI', b'BM', offset + len(body), 0, 0, offset)
    info = struct.pack('<IiiHHIIiiII', 40, w, h, 1, 1, 0, len(body), 0, 0, 2, 2)
    table = bytes((0, 0, 0, 0)) + bytes((255, 255, 255, 0))
    return head + info + table + body

# ---------------- the scene and mode table ----------------
# File names: SCENE (4 letters) + MODE: 160 = 160x200x16, 320 = 320x200x16,
# 32C = 320x200x4 black/aqua/fuchsia/white, 64C = 640x200x4 black/red/lime/white,
# 64M = 640x200x2 black and white. HILL is the meadow.
MODES = [
    ('160', 160, '16'),
    ('320', 320, '16'),
    ('32C', 320, 'c320'),
    ('64C', 640, 'c640'),
    ('64M', 640, 'k640'),
]
SCENE_TABLE = [
    ('HILL', meadow, MEADOW, ['160', '320', '32C', '64C', '64M']),
    ('DUSK', dusk, DUSK, ['160', '320', '32C', '64C', '64M']),
    ('NITE', night, NIGHT, ['160', '320', '32C', '64C', '64M']),
    ('SNOW', snow, SNOW, ['160', '320', '32C', '64C', '64M']),
    ('COAS', coast, COAST, ['160', '320', '32C', '64C', '64M']),
]
# The two Meadow 16-colour pictures are protected and already in this folder.

def map_for(scene_map, key):
    # 16-colour modes share one map; the other modes have their own designed maps.
    return scene_map['16'] if key == '16' else scene_map[key]

def meadow_legacy(w):
    # The original HILL160 and HILL320 pictures, rebuilt to prove the output is unchanged.
    im = Image.new('P', (w, 200), 9)
    im.putpalette(sum((list(c) for c in PAL), []))
    pix = im.load()
    for y in range(200):
        for x in range(w):
            X = x * 320 / w
            bayer = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]
            if y > 63 and bayer[y % 4][x % 4] < min(6, (y - 63) // 9):
                pix[x, y] = 11
            rear = 120 + 10 * math.sin((X + 20) / 61)
            main = 132 - 31 * math.exp(-((X - 112) / 115) ** 2) + 13 * (X / 320)
            front = 177 + 17 * math.sin((X - 110) / 92)
            if y >= rear:
                pix[x, y] = 2
            if y >= main:
                pix[x, y] = 10
                depth = (y - main) / (200 - main)
                if depth > .40 and (x % 4 == y % 4):
                    pix[x, y] = 2
                if depth > .76 and (x + y) % 2 == 0:
                    pix[x, y] = 2
            if y >= front:
                pix[x, y] = 2
                if y < front + 5 and (x + y) % 2 == 0:
                    pix[x, y] = 10
    d = ImageDraw.Draw(im)
    def cloud(cx, cy, scale):
        spans = [(-19, 19, 8, 12), (-28, 26, 5, 9), (-22, 21, 1, 6), (-15, 11, -5, 4),
                 (-10, 6, -9, 2), (8, 20, -2, 5)]
        for l, r, t, b in spans:
            d.rectangle((round((cx + l * scale) * w / 320), round(cy + t * scale),
                         round((cx + r * scale) * w / 320), round(cy + b * scale)), fill=15)
        for l, r, t, b in [(-25, 20, 9, 11), (-17, 26, 7, 9)]:
            d.rectangle((round((cx + l * scale) * w / 320), round(cy + t * scale),
                         round((cx + r * scale) * w / 320), round(cy + b * scale)), fill=7)
    cloud(69, 37, .85)
    cloud(255, 57, .6)
    cloud(218, 25, .38)
    return im

def contact_sheet(path, rows):
    # One 4:3 tile per mode and scene; each tile is 240 x 180, the shape of the display.
    tw, th = 240, 180
    labels = ['160 16c', '320 16c', '320 4c', '640 4c', '640 2c']
    sheet = Image.new('RGB', (60 + 5 * (tw + 8), len(rows) * (th + 24) + 8), (40, 40, 40))
    draw = ImageDraw.Draw(sheet)
    for r, (name, tiles) in enumerate(rows):
        for c, tile in enumerate(tiles):
            sheet.paste(tile.convert('RGB').resize((tw, th), Image.NEAREST),
                        (60 + c * (tw + 8), 8 + r * (th + 24) + 16))
            draw.text((60 + c * (tw + 8), 8 + r * (th + 24)), labels[c], fill=(230, 230, 230))
        draw.text((4, 8 + r * (th + 24) + 80), name, fill=(230, 230, 230))
    sheet.save(path)

SCENE_NAMES = {'HILL': 'Meadow', 'DUSK': 'Dusk', 'NITE': 'Night', 'SNOW': 'Winter',
               'COAS': 'Coast'}

def build_all(folder):
    rows = []
    for code, fn, smap, _ in SCENE_TABLE:
        tiles = []
        for mode, w, key in MODES:
            name = '%s%s.BMP' % (code, mode)
            if code == 'HILL' and mode in ('160', '320'):
                # protected, already in the folder: show it, never rewrite it
                tiles.append(Image.open(folder / name).convert('P'))
                continue
            im = render(fn, map_for(smap, key), w)
            if key == 'k640':
                data = bmp1_bytes(im)
            else:
                data = bmp4_bytes(im)
            (folder / name).write_bytes(data)
            tiles.append(im)
        rows.append((SCENE_NAMES[code], tiles))
    contact_sheet(folder / 'SCENES.PNG', rows)

if __name__ == '__main__':
    here = P
    build_all(here)
    for w in (160, 320):
        # Rebuild the protected Meadow pictures in memory, and check them against the files.
        same = bmp4_bytes(meadow_legacy(w)) == (here / ('HILL%d.BMP' % w)).read_bytes()
        print('HILL%d.BMP rebuilt and identical: %s' % (w, same))
    for name in sorted(p.name for p in here.glob('*.BMP')):
        print('%-12s %7d bytes' % (name, (here / name).stat().st_size))
