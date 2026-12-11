"""Build the opt-in SL/2 320/640 physical width panel and app witness."""
import argparse
import fcntl
from importlib.machinery import SourceFileLoader
import os
from pathlib import Path
import subprocess

HERE=Path(__file__).resolve().parent
COMMON=SourceFileLoader('width',str(HERE.parents[1]/'BUILD.PY')).load_module()

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('tools','dosbox','out','lease'):
        p.add_argument('--'+name,required=True,type=lambda v:Path(v).resolve())
    args=p.parse_args()
    for path in (args.tools,args.out):
        if any(c in str(path) for c in ('"',chr(13),chr(10))):
            raise ValueError('Invalid mount path')
    args.out.mkdir(parents=True)
    for name in ('WINVIEW.C','WINVIEW.DEF','WINVIEW.RSP','APPCHK.C','APPCHK.DEF','BUILD.BAT'):
        COMMON.copy_dos(HERE/name,args.out/name)
    cfg=args.out/'BUILD.CNF'
    cfg.write_text('[sdl]\nfullscreen=false\noutput=surface\n[dosbox]\nmachine=tandy\nmemsize=16'
        '\n[cpu]\ncore=normal\ncputype=8086_prefetch\ncycles=fixed 200000\n[mixer]\nnosound=true'
        '\n[midi]\nmididevice=none\n[autoexec]\n@echo off\n'
        f'mount C "{args.tools}"\nmount R "{args.out}"\nR:\n')
    env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy',HOME=str(args.out))
    with args.lease.open('rb') as lock,(args.out/'host.log').open('wb') as log:
        fcntl.flock(lock,fcntl.LOCK_EX)
        subprocess.run([args.dosbox,'-nopromptfolder','-conf',cfg,'-c','R:','-c','BUILD.BAT'],
            cwd=args.out,env=env,stdout=log,stderr=subprocess.STDOUT,check=True,timeout=120)
    file=args.out/'BUILD.LOG'
    COMMON.checked(file)
    if 'PASS' not in file.read_text():
        raise RuntimeError('Period toolchain did not finish')
    for name in ('WINVIEW.EXE','APPCHK.EXE'):
        COMMON.set_win30(args.out/name)

if __name__=='__main__':
    main()
