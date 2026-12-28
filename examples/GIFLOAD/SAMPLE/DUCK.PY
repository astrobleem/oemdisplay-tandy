#!/usr/bin/env python3
"""Paint DUCK.GIF, the demo picture: a rubber duck on a sunny pond. Needs Pillow and cairocffi.

  python3 -B examples/GIFLOAD/SAMPLE/DUCK.PY DUCK.GIF

The colors are chosen to land well on 16, 4 and 2 color screens.
"""
import math
import sys

import cairocffi as cairo
from PIL import Image

W, H = 320, 200
s = cairo.ImageSurface(cairo.FORMAT_RGB24, W, H)
c = cairo.Context(s)


def rgb(*v):
    return [x/255 for x in v]


def ball(x, y, rx, ry, light, base, dark):
    g = cairo.RadialGradient(-.35, -.45, .05, 0, 0, 1.05)
    g.add_color_stop_rgb(0, *rgb(*light))
    g.add_color_stop_rgb(.55, *rgb(*base))
    g.add_color_stop_rgb(1, *rgb(*dark))
    c.save()
    c.translate(x, y)
    c.scale(rx, ry)
    c.set_source(g)
    c.arc(0, 0, 1, 0, 2*math.pi)
    c.fill()
    c.restore()


sky = cairo.LinearGradient(0, 0, 0, 130)
sky.add_color_stop_rgb(0, *rgb(40, 200, 255))
sky.add_color_stop_rgb(1, *rgb(140, 238, 255))
c.set_source(sky)
c.paint()
ball(40, 34, 17, 17, (255, 255, 235), (255, 245, 120), (255, 215, 40))
c.set_source_rgb(1, 1, 1)
for x, y, size in ((92, 30, 1), (250, 24, 1.15), (300, 62, .7)):
    for dx, dy, r in ((-15, 3, 8), (-4, -3, 11), (9, 0, 9), (20, 4, 6)):
        c.arc(x+dx*size, y+dy*size, r*size, 0, 2*math.pi)
        c.fill()
c.set_source_rgb(*rgb(20, 120, 40))
c.move_to(0, 122)
c.curve_to(60, 96, 110, 116, 160, 118)
c.curve_to(220, 120, 260, 92, 320, 112)
c.line_to(320, 140)
c.line_to(0, 140)
c.fill()

pond = cairo.LinearGradient(0, 122, 0, 200)
pond.add_color_stop_rgb(0, *rgb(10, 90, 190))
pond.add_color_stop_rgb(1, *rgb(0, 20, 110))
c.set_source(pond)
c.rectangle(0, 124, W, H)
c.fill()

yellow = (255, 250, 170), (255, 222, 20), (206, 140, 0)
c.set_source_rgb(*rgb(222, 160, 0))              # tail
c.move_to(78, 134)
c.curve_to(70, 118, 62, 108, 58, 98)
c.curve_to(76, 102, 92, 108, 104, 122)
c.fill()
ball(140, 140, 68, 34, *yellow)
ball(186, 84, 34, 33, *yellow)
c.set_source_rgb(*rgb(255, 222, 20))             # neck
c.move_to(160, 104)
c.curve_to(158, 118, 148, 120, 146, 128)
c.line_to(196, 132)
c.curve_to(200, 122, 204, 116, 206, 108)
c.fill()
c.set_line_width(2.2)                            # wing
c.set_source_rgb(*rgb(176, 112, 0))
c.move_to(98, 130)
c.curve_to(104, 158, 148, 160, 160, 134)
c.curve_to(148, 140, 144, 136, 140, 130)
c.stroke()
c.set_source_rgb(*rgb(255, 96, 0))               # beak
c.move_to(212, 82)
c.curve_to(226, 78, 240, 82, 250, 90)
c.curve_to(238, 98, 224, 98, 213, 94)
c.fill()
c.set_source_rgb(*rgb(190, 40, 0))
c.move_to(214, 93)
c.curve_to(226, 97, 236, 96, 246, 92)
c.curve_to(236, 103, 222, 104, 213, 98)
c.fill()
c.set_source_rgb(*rgb(16, 16, 24))
c.save()
c.translate(197, 76)
c.scale(5.5, 8)
c.arc(0, 0, 1, 0, 2*math.pi)
c.restore()
c.fill()
c.set_source_rgb(1, 1, 1)
c.arc(195.2, 72.5, 2.1, 0, 2*math.pi)
c.fill()

c.set_source(pond)                               # waterline over the duck, then ripples
c.move_to(60, 200)
c.line_to(60, 158)
for x in range(60, 221, 4):
    c.line_to(x, 158+2*math.sin(x/7))
c.line_to(220, 200)
c.fill()
for y, x0, x1, light in ((160, 66, 218, 1), (170, 50, 128, 0), (172, 160, 236, 1), (182, 84, 200, 0),
                         (146, 8, 48, 0), (150, 246, 306, 0), (190, 14, 70, 1), (188, 238, 300, 0)):
    c.set_source_rgb(*(rgb(170, 240, 255) if light else rgb(70, 170, 240)))
    c.set_line_width(2)
    c.move_to(x0, y+2*math.sin(x0/7))
    for x in range(x0, x1, 3):
        c.line_to(x, y+2*math.sin(x/7))
    c.stroke()

picture = Image.frombuffer('RGB', (W, H), bytes(s.get_data()), 'raw', 'BGRX', s.get_stride(), 1)
picture.quantize(256, dither=Image.Dither.NONE).save(sys.argv[1], 'GIF')
