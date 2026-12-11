"""Build only the ColorPlus Win3 stock USER/GDI observation app."""
import argparse
import fcntl
from importlib.machinery import SourceFileLoader
from pathlib import Path

HERE=Path(__file__).resolve().parent

def build(tools,dosbox,lease,out):
    out.mkdir()
    b=SourceFileLoader('cpb',str(HERE.parent/'win-preflight/BUILDWIN.PY')).load_module()
    b.write(out/'CPLAY.C',b.read(HERE/'CPLAY.C'))
    b.write(out/'CPLAY.DEF','NAME CPLAY\nEXETYPE WINDOWS\nCODE PRELOAD MOVEABLE DISCARDABLE\nDATA PRELOAD MOVEABLE MULTIPLE\nHEAPSIZE 4096\nSTACKSIZE 6144\nEXPORTS\n TestWnd @1\n')
    b.write(out/'CPLAY.RSP','CPLAY.OBJ\nCPLAY.EXE\nCPLAY.MAP\nC:\\LIB\\SLIBCEW.LIB C:\\LIB\\LIBW.LIB\nCPLAY.DEF\n')
    b.write(out/'LAYOUT.BAT','@echo off\nR:\nset PATH=C:\\BIN;Z:\\;Z:\\SYSTEM\n'
        'set INCLUDE=C:\\DDK\\286\\INC;C:\\INCLUDE\n'
        'CL /nologo /c /G0 /Gw /AS /Od /W3 CPLAY.C > BUILD.LOG\n'
        'IF ERRORLEVEL 1 GOTO DONE\n'
        'LINK4 /NOE /NOD @CPLAY.RSP >> BUILD.LOG\n'
        'IF ERRORLEVEL 1 GOTO DONE\n'
        'echo PASS >> BUILD.LOG\n:DONE\nexit\n')
    with lease.open('r+b') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX)
        b.do_dos(out,tools,out,dosbox,'LAYOUT.BAT','R:')
    b.checked(out/'BUILD.LOG')
    assert b.read(out/'BUILD.LOG').strip().endswith('PASS')
    p=out/'CPLAY.EXE';x=bytearray(p.read_bytes());ne=int.from_bytes(x[60:64],'little')
    assert x[:2]==b'MZ' and x[ne:ne+2]==b'NE'
    x[ne+62:ne+64]=b'\x00\x03'
    p.write_bytes(x)
    print(f'Win3 read-only layout witness: {len(x)} bytes')

if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    for n in ('tools','dosbox','lease','out'):
        ap.add_argument('--'+n,type=lambda s:Path(s).resolve(),required=True)
    build(**vars(ap.parse_args()))
