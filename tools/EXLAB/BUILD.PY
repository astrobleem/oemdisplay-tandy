#!/usr/bin/env python3
"""Build one Windows 3.0 example with Microsoft C 6 and bind its icon.

  python3 -B tools/EXLAB/BUILD.PY examples/COOKIE --toolchain TOOLS --watcom OW19 \
      --lock EMU.LOCK --out FRESH-DIR

The example's own BUILD.BAT compiles and links in DOSBox-X: TOOLS is mounted
read-only as C: (BIN, INCLUDE, LIB, DDK/286/INC) and a copy of the source as D:.
If NAME.RC exists, Open Watcom's resource compiler then binds it and marks the
program for Windows 3.0. Microsoft's RC does the same job. The build waits for
the shared emulator lock and never runs two emulators at once.
"""
from pathlib import Path
import argparse
import hashlib
import json
import os
import shutil
import struct
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[2]
CONFIG = """[sdl]
output=surface
[dosbox]
machine=tandy
memsize=16
[cpu]
core=normal
cputype=8086_prefetch
cycles=fixed 400000
fpu=false
[mixer]
nosound=true
[midi]
mididevice=none
[autoexec]
@echo off
mount C "{tools}" -ro
mount D "{out}"
D:
SET TMP=D:\\
SET TEMP=D:\\
CALL BUILD.BAT
exit
"""


def header(data):
    """Return the facts that decide how Windows 3.0 loads the program."""
    o = struct.unpack_from('<H', data, 0x3c)[0]
    if data[o:o+2] != b'NE' or data[o+0x36] != 2:
        raise SystemExit('Not a Windows program')
    word = lambda n: struct.unpack_from('<H', data, o+n)[0]
    segs = [struct.unpack_from('<4H', data, o+word(0x22)+8*i) for i in range(word(0x1c))]
    return dict(windows='%d.%02d' % (data[o+0x3f], data[o+0x3e]), heap=word(0x10), stack=word(0x12),
                segments=[dict(kind='data' if s[2] & 1 else 'code', bytes=s[3] or 65536) for s in segs],
                resources=word(0x24) != word(0x26))


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('example', type=Path, help='folder with BUILD.BAT, NAME.C, NAME.DEF and NAME.RSP')
    p.add_argument('--toolchain', type=Path, required=True)
    p.add_argument('--watcom', type=Path, required=True, help='Open Watcom 1.9 folder (for wrc)')
    p.add_argument('--lock', type=Path, required=True, help='shared emulator lock file')
    p.add_argument('--out', type=Path, required=True, help='fresh build folder')
    p.add_argument('--name', help='program to build when the folder has more than one .RSP file')
    p.add_argument('--dosbox', default=shutil.which('dosbox-x'))
    p.add_argument('--wait', type=int, default=600, help='seconds to wait for the lock (default 600)')
    a = p.parse_args()
    src, out = a.example.resolve(), a.out.resolve()
    names = [x.stem for x in src.glob('*.RSP') if a.name in (None, x.stem)]
    if len(names) != 1:
        p.error('expected exactly one .RSP file in '+str(src)+'; choose one with --name')
    name = names[0]
    out.mkdir(parents=True)
    for f in src.iterdir():
        if f.is_file() and f.suffix.upper() in ('.C', '.H', '.DEF', '.RSP', '.BAT', '.RC', '.ICO', '.BMP', '.DLG', '.CUR', '.ASM'):
            shutil.copyfile(f, out/f.name)
    (out/'BUILD.CNF').write_text(CONFIG.format(tools=a.toolchain.resolve(), out=out))
    env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
    deadline = time.monotonic()+a.wait
    while True:
        r = subprocess.run([sys.executable, '-B', str(ROOT/'src/xtpan/EMULOCK.PY'), '--lock', str(a.lock), '--seconds', '180',
                            '--status', str(out/'EMU.JSON'), '--purpose', 'example '+name, '--', a.dosbox, '-conf',
                            str(out/'BUILD.CNF'), '-fastlaunch', '-nomenu', '-exit'], env=env, capture_output=True, text=True)
        if (out/'BUILD.LOG').exists() or time.monotonic() > deadline:
            break
        time.sleep(1)
    log = (out/'BUILD.LOG').read_text(errors='replace') if (out/'BUILD.LOG').exists() else r.stdout+r.stderr
    log = '\n'.join(x for x in log.replace('\r', '').split('\n') if x.strip() and 'Copyright' not in x and 'Microsoft (R)' not in x)
    print(log)
    exe = out/(name+'.EXE')
    if 'PASS' not in log or not exe.is_file():
        raise SystemExit('BUILD FAILED')
    if (out/(name+'.RC')).exists():
        w = dict(os.environ, WATCOM=str(a.watcom), PATH=str(a.watcom/'binl')+':'+os.environ['PATH'], INCLUDE=str(a.watcom/'h/win'))
        r = subprocess.run(['wrc', '-q', '-30', '-k', '-bt=windows', name+'.RC', name+'.EXE'], cwd=out, env=w, capture_output=True, text=True)
        if r.returncode:
            raise SystemExit('RESOURCES FAILED\n'+r.stdout+r.stderr)
    data = exe.read_bytes()
    facts = dict(name=name, bytes=len(data), sha256=hashlib.sha256(data).hexdigest(), **header(data))
    (out/'RESULT.JSON').write_text(json.dumps(facts, indent=1)+'\n')
    print(json.dumps(facts))


if __name__ == '__main__':
    main()
