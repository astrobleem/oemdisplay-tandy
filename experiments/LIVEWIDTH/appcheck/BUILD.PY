#!/usr/bin/env python3
"""Compile the private witness from a fresh MS C6 build view."""
from pathlib import Path
from importlib.machinery import SourceFileLoader
import argparse
p=argparse.ArgumentParser(description=__doc__)
for key in ('out','tools','dosbox'):p.add_argument('--'+key,required=True,type=Path)
a=p.parse_args();here=Path(__file__).resolve().parent
b=SourceFileLoader('livebuild',str(here.parent/'BUILD.PY')).load_module()
out=a.out.resolve();tools=a.tools.resolve()
if any(i in str(out)+str(tools) for i in ('"', '\r','\n')):raise ValueError('bad DOS mount')
out.mkdir()
for name in ('BUILD.BAT','APPCHK.C','APPCHK.DEF','APPCHK.RSP'):b.copy_dos(here/name,out/name)
cfg=out/'build.conf'
cfg.write_text(f'[sdl]\noutput=surface\n[dosbox]\nmachine=tandy\nmemsize=16\n[cpu]\ncore=normal\ncputype=386\ncycles=max\n[mixer]\nnosound=true\n[midi]\nmididevice=none\n[autoexec]\nmount C "{tools}"\nmount P "{out}"\nP:\nBUILD\n')
b.emulator(a.dosbox.resolve(),cfg,out/'host.log')
b.checked(out/'BUILD.LOG');b.set_win30(out/'APPCHK.EXE')
