"""Build the Win3 PC1 profile, viewport and display-cursor test app."""
import argparse
import os
from pathlib import Path
import subprocess

HERE=Path(__file__).resolve().parent

def win_build(tools,dosbox,lease,out,observation=False,transaction=False):
    out.mkdir()
    def put(name,text):
        (out/name).write_bytes(text.replace('\r\n','\n').replace('\n','\r\n').encode('latin1'))
    if observation and transaction:raise ValueError("Choose one witness")
    source='WINOBS.C' if observation else ('WINTXN.C' if transaction else 'P1WIN.C')
    prefix=(HERE/'STOCK.C').read_text()+'\n' if observation or transaction else ''
    if transaction:prefix+=(HERE/'STOCKDC.H').read_text()+'\n'
    put('P1WIN.C',prefix+(HERE/source).read_text())
    put('P1WIN.DEF','NAME P1WIN\nEXETYPE WINDOWS\nCODE PRELOAD MOVEABLE DISCARDABLE\nDATA PRELOAD MOVEABLE MULTIPLE\nHEAPSIZE 4096\nSTACKSIZE 6144\n'+('EXPORTS\n TestWnd @1\n' if observation or transaction else ''))
    put('P1WIN.RSP','P1WIN.OBJ\nP1WIN.EXE\nP1WIN.MAP\nC:\\LIB\\SLIBCEW.LIB C:\\LIB\\LIBW.LIB\nP1WIN.DEF\n')
    put('MKWIN.BAT','''@echo off
R:
set PATH=C:\\BIN;Z:\\;Z:\\SYSTEM
set INCLUDE=C:\\DDK\\286\\INC;C:\\INCLUDE
CL /nologo /c /G0 /Gw /AS /W3 /Os P1WIN.C > BUILD.LOG
if errorlevel 1 goto DONE
LINK4 /NOE /NOD @P1WIN.RSP >> BUILD.LOG
if errorlevel 1 goto DONE
echo PASS >> BUILD.LOG
:DONE
exit
''')
    (out/'build.conf').write_text('[sdl]\noutput=surface\n[dosbox]\nmachine=cga\nmemsize=1\n[cpu]\n'
        'core=normal\ncputype=8086_prefetch\ncycles=fixed 100000\n[mixer]\nnosound=true\n[autoexec]\n'
        f'mount c "{tools}" -ro\nmount r "{out}"\nR:\nMKWIN.BAT\n')
    with lease.open('a+b') as lock,(out/'host.log').open('wb') as log:
        if os.name == 'nt':
            import msvcrt
            # Windows permits locking a region beyond EOF without writing it.
            lock.seek(0)
            # LK_LOCK waits for the native bounded retry period (10 seconds).
            try:
                msvcrt.locking(lock.fileno(),msvcrt.LK_LOCK,1)
            except OSError as exc:
                raise RuntimeError("Could not acquire the emulator build lease") from exc
        else:
            import fcntl
            fcntl.flock(lock,fcntl.LOCK_EX)
        subprocess.run([dosbox,'-conf',out/'build.conf'],cwd=out,stdout=log,stderr=log,check=True,timeout=120)
    log=(out/'BUILD.LOG').read_text(errors='replace')
    if not log.strip().endswith('PASS'):raise RuntimeError(log)
    path=out/'P1WIN.EXE'
    data=bytearray(path.read_bytes())
    ne=int.from_bytes(data[60:64],'little')
    assert data[:2]==b'MZ' and data[ne:ne+2]==b'NE'
    data[ne+62:ne+64]=b'\x00\x03'
    path.write_bytes(data)
    print('Built native PC1 Windows profile witness.',flush=True)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('tools','dosbox','lease','out'):
        p.add_argument('--'+n,type=lambda s:Path(s).resolve(),required=True)
    p.add_argument("--observation",action="store_true")
    p.add_argument("--transaction",action="store_true")
    win_build(**vars(p.parse_args()))
