#!/usr/bin/env python3
"""Prepare the preview rig: Wine set up to look like Windows 3.0 on a Tandy 1000.

  python3 -B tools/EXLAB/RIG.PY --watcom OW19 --rig NEW-DIR

Needs 32-bit Wine 9 (wine32), Xvfb and Open Watcom 1.9, and root for a private
bind mount. It builds two small 16-bit libraries (SHIM) and makes two Wine
folders that use this project's screen fonts and compact window sizes: E for
320x200x16 and C for the other modes. Nothing outside NEW-DIR is changed.
"""
from pathlib import Path
import argparse
import os
import shutil
import struct
import subprocess

HERE = Path(__file__).resolve().parent
FONTS = HERE.parents[1]/'distributions/WINXT'
SO = '/usr/lib/i386-linux-gnu/wine/i386-unix/win32u.so'
OVERRIDES = {
    'XDI': dict(GetDeviceCaps=80, SetTextColor=9, SetBkColor=1, GetNearestColor=154, CreatePen=61, CreateSolidBrush=66,
                CreateCompatibleDC=52, DeleteDC=68, PatBlt=29, BitBlt=34, StretchBlt=35, TextOut=33, ExtTextOut=351,
                LineTo=19, Rectangle=27, RoundRect=28, Ellipse=24, Arc=23, Pie=26, Chord=348, Polygon=36, Polyline=37,
                SetPixel=31, SetDIBitsToDevice=443, StretchDIBits=439, CreateCompatibleBitmap=51, DeleteObject=69,
                GetObject=82, GetBitmapBits=74, SetBitmapBits=106, CreateDIBitmap=442, SetDIBits=440,
                GetVersion=981, GetWinFlags=982, GetFreeSpace=983),
    'XSER': dict(FillRect=81, FrameRect=83, InvertRect=82, DrawText=85, DrawIcon=84, BeginPaint=39, ScrollWindow=61,
                 LoadBitmap=175)}
REAL = {'XDI': 'GDI', 'XSER': 'USER'}
FORWARD = {'XDI': [*range(1, 190), *range(300, 400), *range(439, 452)], 'XSER': [*range(1, 480)]}

# GetWinFlags also tells the shim which code segment asked, for RUN.PY --rom.
FLAGS = '''public XGETWINFLAGS
extrn XFLAGS:far
XGETWINFLAGS:
 push bp
 mov bp,sp
 push word ptr [bp+4]
 call XFLAGS
 pop bp
 retf
'''


def wine_env(prefix, display):
    """A minimal environment; Wine's 32-bit server avoids 64-bit preload helpers."""
    home = Path(prefix).parent/'home'
    home.mkdir(exist_ok=True)
    return dict(HOME=str(home), PATH='/usr/lib/wine:/usr/bin:/bin', LANG='C.UTF-8', DISPLAY=display, WINEPREFIX=str(prefix),
                WINEARCH='win32', WINESERVER='/usr/lib/wine/wineserver32', WINELOADER='/usr/lib/wine/wine',
                WINEDEBUG=os.environ.get('WINEDEBUG', '-all'), WINEDLLOVERRIDES='mscoree,mshtml=')


def shims(watcom, rig):
    env = dict(os.environ, WATCOM=str(watcom), PATH=f"{watcom}/binl:{os.environ['PATH']}", INCLUDE=f'{watcom}/h/win:{watcom}/h')

    def run(*command):
        r = subprocess.run(command, cwd=rig, env=env, capture_output=True, text=True)
        if r.returncode:
            raise SystemExit(' '.join(command)+'\n'+r.stdout+r.stderr)

    for m, over in OVERRIDES.items():
        passed = [n for n in FORWARD[m] if n not in over.values()]
        (rig/(m+'F.ASM')).write_text(
            '.286\n'+''.join(f'extrn R{n}:far\n' for n in passed)+"FWD segment para public 'CODE'\nassume cs:FWD\n" +
            ''.join(f'public T{n}\nT{n}:\n jmp far ptr R{n}\n' for n in passed) +
            (FLAGS if m == 'XDI' else '')+'FWD ends\nend\n')
        run('wasm', '-q', '-zq', f'-fo={m}F.o', m+'F.ASM')
        shutil.copyfile(HERE/'SHIM'/(m+'.C'), rig/(m.lower()+'.c'))
        run('wcc', '-q', '-bt=windows', '-bd', '-ml', '-zu', '-zc', '-s', '-os', '-w3', f'-fo={m}.o', m.lower()+'.c')
        link = f'system windows_dll\nname {m}.DLL\noption quiet,heapsize=1024\nfile {m}.o,{m}F.o\nlibrary windows\n'
        link += ''.join(f"import R{n} {REAL[m]}.{n}\n" for n in passed)+''.join(f'export T{n}.{n}=T{n}\n' for n in passed)
        link += ''.join(f'export X{k.upper()}.{v}=X{k.upper()}\n' for k, v in over.items())
        link += 'export XCOUNT.990=XCOUNT\nimport ALLOCCSTODSALIAS KERNEL.170\nimport GETSELECTORLIMIT KERNEL.188\n' if m == 'XDI' else 'import XCOUNT XDI.990\nimport XCREATEDIBITMAP XDI.442\n'
        (rig/(m+'.LNK')).write_text(link)
        run('wlink', f'@{m}.LNK')


def wide(s):
    return s.encode('utf-16le')


def font(data, face):
    """Give a project font a private face name, so that Wine cannot pick another one."""
    b = bytearray(data)
    o = struct.unpack_from('<H', b, 0x3c)[0]
    table = o+struct.unpack_from('<H', b, o+0x24)[0]
    shift = struct.unpack_from('<H', b, table)[0]
    p = table+2
    while True:
        kind, count = struct.unpack_from('<HH', b, p)
        if kind == 0:
            return bytes(b)
        for i in range(count if kind == 0x8008 else 0):
            q = struct.unpack_from('<H', b, p+8+12*i)[0] << shift
            f = q+struct.unpack_from('<I', b, q+105)[0]
            e = b.index(0, f)
            b[f:e] = face[:e-f].ljust(e-f, b'\0')
            struct.pack_into('<H', b, q+83, 400)
        p += 8+12*count


def stock_fonts(system, fixed, out):
    """Private copy of win32u.so whose stock fonts are the project's, at their real heights."""
    b = bytearray(Path(SO).read_bytes())
    for old, new, height in (('System', 'XTSyst', system), ('Courier', 'XTFixd', fixed)):
        key, at, n = wide(old+'\0'), -1, 0
        while (at := b.find(key, at+1)) >= 0:
            f = struct.unpack_from('<5i', b, at-28)
            if 10 <= f[0] <= 18 and f[4] in (400, 700) and f[2:4] == (0, 0):
                struct.pack_into('<5i', b, at-28, height, 0, 0, 0, 400)
                b[at:at+len(key)] = wide(new+'\0').ljust(len(key), b'\0')
                n += 1
        if n < 14:
            raise SystemExit(f'Unexpected Wine build: found {n} stock fonts named {old}; the rig is written for Wine 9.0')
    out.write_bytes(b)


def prefix(rig, base, key, system, fixed, system_h, fixed_h, caption, menu, scroll):
    p = rig/('pfx'+key)
    shutil.copytree(base, p, symlinks=True)
    (p/'drive_c/windows/Fonts/XTSYST.FON').write_bytes(font((FONTS/system).read_bytes(), b'XTSyst'))
    (p/'drive_c/windows/Fonts/XTFIXD.FON').write_bytes(font((FONTS/fixed).read_bytes(), b'XTFixd'))
    stock_fonts(system_h, fixed_h, rig/f'win32u{key}.so')
    logfont = struct.pack('<5i8B', system_h, 0, 0, 0, 400, 0, 0, 0, 0, 0, 0, 0, 34)+wide('XTSyst').ljust(64, b'\0')
    sizes = dict(CaptionHeight=caption, CaptionWidth=caption, SmCaptionHeight=caption, SmCaptionWidth=caption, MenuHeight=menu,
                 MenuWidth=menu, ScrollHeight=scroll, ScrollWidth=scroll, BorderWidth=0)
    white, black, navy, light = '255 255 255', '0 0 0', '0 0 128', '192 192 192'
    colors = dict(ActiveTitle=navy, GradientActiveTitle=navy, TitleText=white, InactiveTitle=white, GradientInactiveTitle=white,
                  InactiveTitleText=black, Menu=white, MenuBar=white, MenuText=black, Window=white, WindowText=black,
                  WindowFrame=black, ButtonFace=light, ButtonShadow='128 128 128', ButtonHilight=white, ButtonText=black,
                  Background=light, ActiveBorder=light, InactiveBorder=white, Hilight=navy, HilightText=white)
    lines = ['REGEDIT4', '', '[HKEY_CURRENT_USER\\Control Panel\\Desktop\\WindowMetrics]']
    lines += [f'"{k}"="{v}"' for k, v in sizes.items()]
    lines += [f'"{k}Font"=hex:'+','.join('%02x' % x for x in logfont) for k in ('Caption', 'SmCaption', 'Menu', 'Status', 'Message', 'Icon')]
    for where in ('Windows NT', 'Windows'):
        lines += ['', f'[HKEY_LOCAL_MACHINE\\Software\\Microsoft\\{where}\\CurrentVersion\\Fonts]', '"XTSyst"="XTSYST.FON"', '"XTFixd"="XTFIXD.FON"']
    lines += ['', '[HKEY_CURRENT_USER\\Software\\Wine\\X11 Driver]', '"UseTakeFocus"="N"', '"Decorated"="N"', '"Managed"="N"',
              '', '[HKEY_CURRENT_USER\\Control Panel\\Colors]']+[f'"{k}"="{v}"' for k, v in colors.items()]
    (p/'rig.reg').write_text('\n'.join(lines)+'\n')
    env = wine_env(p, ':19')
    subprocess.run(['/usr/lib/wine/wine', 'regedit', '/S', str(p/'rig.reg')], env=env, capture_output=True, timeout=200)
    subprocess.run(['/usr/lib/wine/wineserver32', '-w'], env=env, timeout=100)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--watcom', type=Path, required=True)
    p.add_argument('--rig', type=Path, required=True)
    a = p.parse_args()
    rig = a.rig.resolve()
    rig.mkdir(parents=True)
    shims(a.watcom.resolve(), rig)
    x = subprocess.Popen(['Xvfb', ':19', '-screen', '0', '640x480x24', '-nolisten', 'tcp'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        env = wine_env(rig/'base', ':19')
        subprocess.run(['/usr/lib/wine/wine', 'wineboot', '-i'], env=env, capture_output=True, timeout=300, check=True)
        subprocess.run(['/usr/lib/wine/wineserver32', '-w'], env=env, timeout=100)
        prefix(rig, rig/'base', 'E', 'XTESYS.FON', 'XTEFIX.FON', 12, 10, 14, 13, 14)
        prefix(rig, rig/'base', 'C', 'XTCSYS.FON', 'XTCFIX.FON', 8, 8, 10, 9, 10)
    finally:
        x.terminate()
        x.wait()
    print('Rig ready in', rig)


if __name__ == '__main__':
    main()
