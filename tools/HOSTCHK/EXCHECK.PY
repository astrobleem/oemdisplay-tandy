#!/usr/bin/env python3
"""Host checks that tie the examples to the packets made from them. No compiler, no emulator.

appset  runs tools/APPSET/PACK.PY as it is. Only its compiler is replaced: the accepted COOKSET
        and MINESET supply the three compiled files. The packer picks the programs, checks their
        pins and packs them, and all four results must equal the accepted ones byte for byte.
        This fails when something else is put in the place of the accepted Cookie.
box     BOX.H is the same in every example that uses it.
"""
import contextlib
import importlib.machinery
import importlib.util
import io
import struct
import sys
import tempfile
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
BIN = ROOT/'tools/APPSET/BIN'
BOX = ('COOKIE2', 'SLOSH', 'XTEYES/SOURCE', 'EXJOY')


def appset():
    loader = importlib.machinery.SourceFileLoader('appset_pack', str(ROOT/'tools/APPSET/PACK.PY'))
    pack = importlib.util.module_from_spec(importlib.util.spec_from_loader(loader.name, loader))
    loader.exec_module(pack)

    def compiled(watcom, out, args):
        name = next(a[4:] for a in args if a.startswith('-fe='))
        if name == 'MINERUN.EXE':
            with zipfile.ZipFile(BIN/'MINESET.ZIP') as z:
                data = z.read(name)
        else:
            data = (BIN/name).read_bytes()
            last, pages = struct.unpack_from('<HH', data, 2)
            data = data[:pages*512-(512-last if last else 0)]       # the program without its packet
        (out/name).write_bytes(data)
    pack.run = compiled
    with tempfile.TemporaryDirectory(prefix='excheck-') as temp:
        tools = Path(temp)/'watcom'
        for name in ('h/win/windows.h', 'binnt/wcl.exe', 'binnt/wcc.exe', 'binnt/wlink.exe'):
            (tools/name).parent.mkdir(parents=True, exist_ok=True)
            (tools/name).write_bytes(b'')
        with contextlib.redirect_stdout(io.StringIO()):
            pack.build(tools, Path(temp)/'out')
        for name in ('COOKSET.EXE', 'COOKSET.ZIP', 'MINESET.EXE', 'MINESET.ZIP'):
            if (Path(temp)/'out'/name).read_bytes() != (BIN/name).read_bytes():
                raise SystemExit('FAIL '+name+' differs from the accepted packet')
    print('PASS the packer picks the accepted Cookie and Minesweeper; COOKSET and MINESET are unchanged')


def box():
    texts = {(ROOT/'examples'/n/'BOX.H').read_bytes() for n in BOX}
    if len(texts) != 1:
        raise SystemExit('FAIL BOX.H differs between '+', '.join(BOX))
    print('PASS BOX.H is the same in', len(BOX), 'examples')


if __name__ == '__main__':
    sys.dont_write_bytecode = True
    appset()
    box()
