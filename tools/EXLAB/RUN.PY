#!/usr/bin/env python3
"""Run a 16-bit example in a Tandy-like preview, drive it, take pictures, count its drawing.

  python3 -B tools/EXLAB/RUN.PY examples/COOKIE/COOKIE.EXE --rig RIG --out NEW-DIR \
      --mode all -- wait:1 shot:start key:space mark:click

Modes: 160x200x16 320x200x16 320x200x4 640x200x4 640x200x2, or all.
Steps: wait:SEC  shot:NAME  mark:NAME  key:NAME[,NAME]  hold:KEY:SEC  type:TEXT
       click:X,Y  rclick:X,Y  move:X,Y  drag:X1,Y1,X2,Y2     (screen pixels of that mode)
mark: prints the drawing calls and pixels since the last mark, on the screen and in
memory bitmaps, and an estimate of
the time an 8088 would need, from the per-call and per-pixel costs in README.MD.
--real answers version, mode and memory questions like real-mode Windows 3.00 on an
8088. Do not use it for a program that then touches hardware.
--rom FILE gives a program that reads the BIOS ROM a made-up 64 KB picture of F000:0000.
--driver TEXT is the display driver name that SETUP would have put in SYSTEM.INI.
--taskbar keeps Wine's own taskbar, which is not part of Windows 3.0 and is hidden otherwise.

This is a preview, not a qualification: see README.MD for what it cannot show.
"""
from pathlib import Path
import argparse
import importlib.machinery
import os
import shutil
import signal
import struct
import subprocess
import sys
import time

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
RIG = importlib.machinery.SourceFileLoader('rig', str(HERE/'RIG.PY')).load_module()
MODES = ('160x200x16', '320x200x16', '320x200x4', '640x200x4', '640x200x2')
LOGICAL = [(0, 0, 0), (0, 0, 128), (0, 128, 0), (0, 128, 128), (128, 0, 0), (128, 0, 128), (128, 128, 0), (192, 192, 192),
           (128, 128, 128), (0, 0, 255), (0, 255, 0), (0, 255, 255), (255, 0, 0), (255, 0, 255), (255, 255, 0), (255, 255, 255)]
MONITOR = [(0, 0, 0), (0, 0, 170), (0, 170, 0), (0, 170, 170), (170, 0, 0), (170, 0, 170), (170, 85, 0), (170, 170, 170),
           (85, 85, 85), (85, 85, 255), (85, 255, 85), (85, 255, 255), (255, 85, 85), (255, 85, 255), (255, 255, 85), (255, 255, 255)]
PALETTE = {'160x200x16': range(16), '320x200x16': range(16), '320x200x4': (0, 11, 13, 15), '640x200x4': (0, 12, 10, 15), '640x200x2': (0, 15)}
DRIVER = {'160x200x16': 'Tandy EX/HX 160x200 16 colors', '320x200x16': 'Tandy EX/HX 320x200 16 colors', '320x200x4': 'Tandy EX/HX 320x200 4 colors',
          '640x200x4': 'Tandy EX/HX 640x200 4 colors', '640x200x2': 'Tandy EX/HX 640x200 2 colors'}
CALL_MS = 8.0
MEMORY_US = 25.0
PIXEL_US = {'16': 40.0, '4': 12.0, '2': 5.0}
BAYER = np.array([[0, 32, 8, 40, 2, 34, 10, 42], [48, 16, 56, 24, 50, 18, 58, 26], [12, 44, 4, 36, 14, 46, 6, 38], [60, 28, 52, 20, 62, 30, 54, 22],
                  [3, 35, 11, 43, 1, 33, 9, 41], [51, 19, 59, 27, 49, 17, 57, 25], [15, 47, 7, 39, 13, 45, 5, 37], [63, 31, 55, 23, 61, 29, 53, 21]])


def retarget(data, real):
    """Point the program's GDI and USER imports at the measuring libraries."""
    b = bytearray(data)
    word = lambda at: struct.unpack_from('<H', b, at)[0]
    o = word(0x3c)
    if b[o:o+2] != b'NE' or b[o+0x36] != 2:
        raise SystemExit('Not a 16-bit Windows program')
    names, mods = o+word(o+0x2a), o+word(o+0x28)
    found = []
    for i in range(word(o+0x1e)):
        q = names+word(mods+2*i)
        name = bytes(b[q+1:q+1+b[q]])
        name = {b'GDI': b'XDI', b'USER': b'XSER'}.get(name, name)
        b[q+1:q+1+len(name)] = name
        found.append(name)
    if real and b'XDI' in found:
        shift, kernel, xdi = word(o+0x32) or 9, found.index(b'KERNEL')+1, found.index(b'XDI')+1
        for i in range(word(o+0x1c)):
            seg = o+word(o+0x22)+8*i
            if word(seg+4) & 0x100:
                q = (word(seg) << shift)+(word(seg+2) or 65536)
                for k in range(word(q)):
                    e = q+2+8*k
                    if b[e+1] & 3 == 1 and word(e+4) == kernel and word(e+6) in (3, 132, 169):
                        struct.pack_into('<HH', b, e+4, xdi, {3: 981, 132: 982, 169: 983}[word(e+6)])
    return bytes(b)


class Session:
    def __init__(self, a, mode):
        self.mode, self.out = mode, a.out/mode if a.mode == 'all' else a.out
        self.w, self.h, self.colors = mode.split('x')
        self.w, self.h = int(self.w), int(self.h)
        self.out.mkdir(parents=True, exist_ok=True)
        key = 'E' if mode == '320x200x16' else 'C'
        prefix = a.rig/f'run{a.slot}{key}'
        if not prefix.exists():
            shutil.copytree(a.rig/('pfx'+key), prefix, symlinks=True)
        self.app = prefix/'drive_c/APP'
        shutil.rmtree(self.app, ignore_errors=True)
        self.app.mkdir()
        self.name = a.program.name.upper()
        (self.app/self.name).write_bytes(retarget(a.program.read_bytes(), a.real))
        for lib in ('XDI', 'XSER'):                 # programs marked below 3.0 look for .EXE libraries
            for ext in ('.DLL', '.EXE'):
                shutil.copyfile(a.rig/(lib+'.DLL'), prefix/'drive_c/windows/system'/(lib+ext))
        for f in a.files:
            shutil.copyfile(f, self.app/Path(f).name.upper())
        rom = ''
        if a.rom:
            shutil.copyfile(a.rom, self.app/'ROM.BIN')
            rom = 'rom=C:\\APP\\ROM.BIN\n'
        (prefix/'drive_c/windows/win.ini').write_text(f'[exlab]\nmode={mode}\ntaskbar={int(a.taskbar)}\nlog=C:\\APP\\EXLAB.LOG\n{rom}[windows]\nload=\nrun=\n')
        (prefix/'drive_c/windows/system.ini').write_text(f'[boot.description]\ndisplay.drv={a.driver or DRIVER[mode]}\n')
        self.display = f':{20+a.slot}'
        self.env = RIG.wine_env(prefix, self.display)
        self.x = subprocess.Popen(['Xvfb', self.display, '-screen', '0', f'{self.w}x{self.h}x24', '-nolisten', 'tcp'],
                                  stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        time.sleep(.5)
        command = f"mount --bind '{a.rig}/win32u{key}.so' {RIG.SO} && cd '{self.app}' && " \
                  f"exec wine explorer /desktop=T,{self.w}x{self.h} 'C:\\APP\\{self.name}' {a.args}"
        self.log = open(self.out/'WINE.LOG', 'wb')
        self.p = subprocess.Popen(['unshare', '-m', '/bin/sh', '-c', command], env=self.env, stdout=self.log, stderr=self.log, start_new_session=True)
        self.last, self.then = [0]*7, time.monotonic()
        time.sleep(3)

    def cost(self):
        try:
            v = (self.app/'EXLAB.LOG').read_text().split()
        except OSError:
            v = []
        return [int(x) for x in v[:7]] if len(v) >= 7 else [0]*7

    def mark(self, name):
        time.sleep(.3)
        n, now = self.cost(), time.monotonic()
        s, (calls, pixels, hidden, text, _, steps) = now-self.then, [b-a for a, b in zip(self.last[1:], n[1:])]
        ms = (calls+steps)*CALL_MS+pixels*PIXEL_US[self.colors]/1000+hidden*MEMORY_US/1000
        print(f'cost {name:10} {s:5.1f}s  screen calls {calls:5} ({calls/s:.1f}/s) pixels {pixels:7}  '
              f'memory calls {steps:5} ({steps/s:.1f}/s) pixels {hidden:7}  text {text:4}  8088 drawing estimate {ms:7.0f} ms = {ms/s/10:.0f}% of real time')
        self.last, self.then = n, now

    def shot(self, name):
        raw = self.out/(name+'.RAW.png')
        subprocess.run(['import', '-display', self.display, '-window', 'root', str(raw)], check=True)
        im = np.array(Image.open(raw).convert('RGB')).astype(np.int32)
        raw.unlink()
        pal = list(PALETTE[self.mode])
        want = np.array([LOGICAL[i] for i in pal], dtype=np.int32)
        d = ((im[:, :, None, :]-want[None, None])**2).sum(-1)
        off = d.min(-1) > 0
        index = d.argmin(-1)
        if off.any():                               # a driver dithers colors that it does not have
            t = (np.tile(BAYER, (self.h//8+1, self.w//8+1))[:self.h, :self.w, None]/64-.5)*(110 if len(pal) > 2 else 250)
            index = np.where(off, (((im+t)[:, :, None, :]-want[None, None])**2).sum(-1).argmin(-1), index)
        picture = Image.fromarray(np.array([MONITOR[i] for i in pal], dtype=np.uint8)[index])
        sx = {160: 4, 320: 2, 640: 1}[self.w]
        picture.resize((self.w*sx, self.h*2), Image.NEAREST).save(self.out/(name+'.png'))
        print(f'shot {name:10} dithered pixels {int(off.sum())}')

    def key(self, *command):
        subprocess.run(['xdotool', *map(str, command)], env=self.env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    def step(self, text):
        kind, _, v = text.partition(':')
        if kind in ('shot', 'mark'):
            getattr(self, kind)(v)
        elif kind == 'wait':
            time.sleep(float(v))
        elif kind == 'key':
            for k in v.split(','):
                self.key('key', '--delay', 40, k)
                time.sleep(.06)
        elif kind == 'hold':
            k, s = v.split(':')
            self.key('keydown', k)
            time.sleep(float(s))
            self.key('keyup', k)
        elif kind == 'type':
            self.key('type', '--delay', 50, v)
        elif kind == 'move':
            self.key('mousemove', *v.split(','))
        elif kind in ('click', 'rclick'):
            button = 1 if kind == 'click' else 3
            self.key('mousemove', *v.split(','))
            time.sleep(.08)
            self.key('mousedown', button)
            time.sleep(.06)
            self.key('mouseup', button)
        elif kind == 'drag':
            x, y, x2, y2 = map(int, v.split(','))
            self.key('mousemove', x, y)
            self.key('mousedown', 1)
            for i in range(1, 13):
                self.key('mousemove', x+(x2-x)*i//12, y+(y2-y)*i//12)
                time.sleep(.06)
            self.key('mouseup', 1)
        else:
            raise SystemExit('Unknown step '+text)

    def close(self):
        alive = self.p.poll() is None
        subprocess.run(['/usr/lib/wine/wineserver32', '-k'], env=self.env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            self.p.wait(5)
        except subprocess.TimeoutExpired:
            os.killpg(self.p.pid, signal.SIGKILL)
        self.x.terminate()
        self.x.wait()
        self.log.close()
        keep = self.out/'FILES'
        shutil.rmtree(keep, ignore_errors=True)
        keep.mkdir()
        for f in self.app.iterdir():
            if f.is_file() and f.name not in (self.name, 'EXLAB.LOG', 'ROM.BIN'):
                shutil.copy(f, keep/f.name)
        return alive


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('program', type=Path)
    p.add_argument('--rig', type=Path, required=True)
    p.add_argument('--out', type=Path, required=True)
    p.add_argument('--mode', default='320x200x16', choices=(*MODES, 'all'))
    p.add_argument('--args', default='', help='command line for the program')
    p.add_argument('--files', nargs='*', default=[], help='files to put beside the program')
    p.add_argument('--real', action='store_true')
    p.add_argument('--taskbar', action='store_true')
    p.add_argument('--rom', type=Path)
    p.add_argument('--driver')
    p.add_argument('--slot', type=int, default=0, help='0 to 9; use different numbers to run side by side')
    p.add_argument('steps', nargs='*')
    a = p.parse_args()
    a.rig, a.out = a.rig.resolve(), a.out.resolve()
    for mode in MODES if a.mode == 'all' else (a.mode,):
        print('==', a.program.name, mode, flush=True)
        s = Session(a, mode)
        try:
            for step in a.steps:
                s.step(step)
        finally:
            print('still running at the end:', s.close(), flush=True)


if __name__ == '__main__':
    sys.exit(main())
