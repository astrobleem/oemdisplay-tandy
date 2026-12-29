#!/usr/bin/env python3
"""Build the next EX/HX package with newer programs in the released R4 packet.

  python3 -B tools/FONTPACK/EXAPPS.PY --r4 R4 --watcom OW19 --out FRESH-DIR \
      --app PINBALL.EXE=examples/PINBALL/PINBALL.EXE --app TABOUT.EXE=NEW/TABOUT.EXE \
      --name "Pinball=Wonderland Pinball" --name "About Windows XT=About This XT" \
      --menu "&About This Tandy=&About This XT"

This is EXCUBE.PY's recipe for any program that R4 already carries. R4 is its output
folder: the released WXTEXR4.ZIP and the native installer sources beside it. Each --app
replaces one file of the same name; each --name renames one Programs entry in the
TSHELL.INI that a new installation gets; each --menu shortens a menu text inside R4's own
TSHELL.EXE, so that the shell stays otherwise byte for byte the tested one. The only other files that change are SETUP.EXE
and FIXXT.EXE, because they hold the sizes and checksums. R4 itself is never touched.

The result is a candidate until it has passed a real Windows 3.0 update and undo.
"""
from pathlib import Path
import argparse
import os
import re
import runpy
import shutil
import struct
import subprocess
import zipfile

HERE = Path(__file__).resolve().parent
CUBE = runpy.run_path(str(HERE/'EXCUBE.PY'))
require, sha, read_zip = CUBE['require'], CUBE['sha'], CUBE['read_zip']
text_write, replace_size, replace_pin = CUBE['text_write'], CUBE['replace_size'], CUBE['replace_pin']
PACKET = 'WXTEXAPP.ZIP'
INI = 'WINXT/TSHELL.INI'
SHELL = 'WINXT/TSHELL.EXE'
FIX = 'WINXT/FIXXT.EXE'
SETUP = 'SETUP.EXE'


def check_program(name, data):
    require(data[:2] == b'MZ' and len(data) > 64, 'Not a program: '+name)
    ne = struct.unpack_from('<I', data, 0x3c)[0]
    require(data[ne:ne+2] == b'NE' and data[ne+0x36] == 2, 'Not a Windows program: '+name)
    require(not struct.unpack_from('<H', data, ne+12)[0] & 8, 'Protected mode only: '+name)
    require(struct.unpack_from('<H', data, ne+0x3e)[0] <= 0x300, 'Needs a later Windows than 3.0: '+name)


def fix_sizes(path, sizes):
    """FIXXT.C lists each installed file's length."""
    s = path.read_text(encoding='ascii')
    names = re.findall(r'"([A-Z0-9.]+)"', re.search(r'static const char \*names\[\]=\{(.*?)\};', s)[1])
    m = re.search(r'static unsigned long sizes\[\]=\{(.*?)\};', s)
    values = m[1].split(',')
    require(len(names) == len(values), 'R4 FIXXT inventory malformed')
    for name, (old, new) in sizes.items():
        require(names.count(name) == 1, 'FIXXT does not install '+name)
        k = names.index(name)
        require(values[k] == f'{old}UL', 'R4 size changed for '+name)
        values[k] = f'{new}UL'
    text_write(path, s[:m.start(1)]+','.join(values)+s[m.end(1):])


def compile_one(source, out, before, after, watcom):
    out.mkdir()
    for p in source.iterdir():
        if p.suffix.upper() in ('.C', '.H', '.ASM'):
            shutil.copyfile(p, out/p.name)
    table, pins = out/'SETFILES.H', out/'SETPINS.H'
    changed = {n[6:]: (before[n], after[n]) for n in after if after[n] != before[n]}
    for name, (old, new) in changed.items():
        if len(old) != len(new):
            replace_size(table, name, len(old), len(new))
        replace_pin(pins, name, old, new)
    fix_sizes(out/'FIXXT.C', {n: (len(old), len(new)) for n, (old, new) in changed.items()})
    folder = next((watcom/d for d in ('binl', 'binnt') if (watcom/d).is_dir()), None)
    require(folder, 'Open Watcom 1.9 required')
    env = dict(os.environ, WATCOM=str(watcom), INCLUDE=str(watcom/'h'), PATH=str(folder)+os.pathsep+os.environ['PATH'])

    def run(name, *options):
        subprocess.run([str(folder/('wcl.exe' if folder.name == 'binnt' else 'wcl')), '-zq', '-bt=dos', '-0', '-os', *options,
                        '-fe='+name+'.EXE', name+'.C'], cwd=out, env=env, check=True)

    run('FIXXT', '-ms', '-k8192')
    fixed = (out/'FIXXT.EXE').read_bytes()
    if len(fixed) != len(before[FIX]):
        replace_size(table, 'FIXXT.EXE', len(before[FIX]), len(fixed))
    replace_pin(pins, 'FIXXT.EXE', before[FIX], fixed)
    run('SETUP', '-ml', '-zc')
    return fixed, (out/'SETUP.EXE').read_bytes()


def rename(ini, names):
    s = ini.decode('ascii')
    for old, new in names:
        s, n = re.subn(r'(?m)^(Name\d+=)'+re.escape(old)+r'\r$', lambda m: m[1]+new+'\r', s)
        require(n == 1 and len(new) <= 23, 'No single Programs entry named '+old)
    return s.encode('ascii')


def retitle(shell, texts):
    for old, new in texts:
        a, b = (x.encode('ascii')+b'\0' for x in (old, new))
        require(len(b) <= len(a) and shell.count(b'\0'+a) > 0, 'No menu text to shorten: '+old)
        shell = shell.replace(b'\0'+a, b'\0'+b.ljust(len(a), b'\0'))
    return shell


def build(a):
    r4, out = a.r4.resolve(), a.out.resolve()
    require(not out.exists(), 'Fresh output required')
    archive = r4/'WXTEXR4.ZIP'
    require(sha(archive.read_bytes()) == CUBE['R4_SHA'], 'Not the released R4 archive')
    before = read_zip(archive)
    after = dict(before)
    for item in a.app:
        name, _, path = item.partition('=')
        require('WINXT/'+name in before and name.endswith('.EXE'), 'R4 has no program '+name)
        data = Path(path).read_bytes()
        check_program(name, data)
        require(data != before['WINXT/'+name], name+' is the same as in R4')
        after['WINXT/'+name] = data
    after[SHELL] = retitle(after[SHELL], [tuple(x.split('=', 1)) for x in a.menu])
    after[INI] = rename(before[INI], [tuple(x.split('=', 1)) for x in a.name])
    wanted = {n for n in after if after[n] != before[n]}
    out.mkdir(parents=True)
    first = compile_one(r4/'native', out/'native', before, after, a.watcom.resolve())
    second = compile_one(r4/'native', out/'repeat', before, after, a.watcom.resolve())
    require(first == second and all(x.startswith(b'MZ') for x in first), 'Installer rebuild differs')
    shutil.rmtree(out/'repeat')
    after[FIX], after[SETUP] = first
    require({n for n in after if after[n] != before[n]} == wanted | {FIX, SETUP}, 'Unexpected package changes')
    for name, data in after.items():
        target = out/'expanded'/name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)
    with zipfile.ZipFile(out/PACKET, 'w', compression=zipfile.ZIP_STORED) as z:
        for name, data in sorted(after.items()):
            item = zipfile.ZipInfo(name, (1980, 1, 1, 0, 0, 0))
            item.create_system = 0
            item.external_attr = 32
            z.writestr(item, data)
    require(read_zip(out/PACKET) == after, 'Package readback failed')
    for name in sorted(wanted | {FIX, SETUP}):
        print(f'{name:20} {len(before[name]):7,} -> {len(after[name]):7,} bytes  {sha(after[name])}')
    print(f'{PACKET}: {(out/PACKET).stat().st_size:,} bytes  {sha((out/PACKET).read_bytes())}')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--r4', type=Path, required=True)
    p.add_argument('--watcom', type=Path, required=True)
    p.add_argument('--out', type=Path, required=True)
    p.add_argument('--app', action='append', default=[], metavar='NAME.EXE=PATH')
    p.add_argument('--name', action='append', default=[], metavar='OLD=NEW')
    p.add_argument('--menu', action='append', default=[], metavar='OLD=NEW')
    build(p.parse_args())
