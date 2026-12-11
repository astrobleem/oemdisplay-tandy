"""Build the .8086 PC1 B000 viewport witness with MASM, LINK and EXE2BIN."""
import argparse
import fcntl
from pathlib import Path
from subprocess import run

HERE=Path(__file__).resolve().parent

def build(tools,dosbox,lease,out):
    out=out.resolve()
    tools=tools.resolve()
    for p in (out,tools):
        if any(c in str(p) for c in '"\n\r'):
            raise ValueError('invalid emulator mount')
    with lease.open('r+b') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX)
        out.mkdir()
        for name in ('P1TEST.ASM','P1PAN.INC'):
            (out/name).write_bytes((HERE/name).read_bytes().replace(b'\r\n',b'\n').replace(b'\n',b'\r\n'))
        batch=(
            '@echo off\nR:\n'
            'T:\\BIN\\MASM P1TEST.ASM,P1TEST.OBJ,P1TEST.LST,NUL; > BUILD.LOG\n'
            'IF ERRORLEVEL 1 GOTO DONE\n'
            'T:\\BIN\\LINK P1TEST.OBJ,P1TEST.EXE,NUL,,; >> BUILD.LOG\n'
            'IF ERRORLEVEL 1 GOTO DONE\n'
            'T:\\DDK\\TOOLS\\EXE2BIN P1TEST.EXE P1TEST.COM >> BUILD.LOG\n'
            'IF ERRORLEVEL 1 GOTO DONE\n'
            'ECHO PASS >> BUILD.LOG\n'
            ':DONE\nEXIT\n'
        )
        (out/'BUILD.BAT').write_bytes(batch.replace('\n','\r\n').encode('ascii'))
        (out/'build.conf').write_text(
            '[sdl]\noutput=surface\n[dosbox]\nmachine=cga\nmemsize=1\n'
            '[cpu]\ncore=normal\ncputype=8086_prefetch\ncycles=fixed 100000\n'
            '[mixer]\nnosound=true\n[autoexec]\n'
            f'mount t "{tools}" -ro\nmount r "{out}"\nR:\nBUILD.BAT\n'
        )
        with (out/'host.log').open('wb') as log:
            run([dosbox,'-conf',out/'build.conf'],cwd=out,stdout=log,stderr=log,timeout=120,check=True)
    log=(out/'BUILD.LOG').read_bytes()
    if not log.replace(b'\r',b'').rstrip().endswith(b'PASS'):
        raise RuntimeError(log.decode(errors='replace'))
    image=(out/'P1TEST.COM').read_bytes()
    if len(image)>60*1024 or image[:1] not in (b'\xe9',b'\xeb'):
        raise ValueError('not the expected flat COM')
    print(f'MASM .8086 PC1 viewport fixture: {len(image)} bytes')

if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    for name in ('tools','dosbox','lease','out'):
        ap.add_argument('--'+name,type=Path,required=True)
    build(**vars(ap.parse_args()))
