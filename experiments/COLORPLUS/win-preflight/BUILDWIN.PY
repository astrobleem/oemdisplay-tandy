"""Build the opt-in, no-layout-write ColorPlus Win3 real-mode preflight.

REPO is a source checkout with the existing CPPAN producer. TOOLS is the
owner-authorized Win3 DDK + toolchain view. Outputs stay in a fresh
disposable directory; the existing CPPAN release and base are untouched.
"""
import argparse
import fcntl
from importlib.machinery import SourceFileLoader
import os
from pathlib import Path
import re
import shutil
import subprocess as sp
import sys

HERE=Path(__file__).resolve().parent

def module(p):
    return SourceFileLoader('cp'+p.stem.lower(),str(p)).load_module()

def read(p):
    return p.read_bytes().decode('latin1').replace('\r\n','\n')

def write(p,s):
    p.write_bytes(s.replace('\r\n','\n').replace('\n','\r\n').encode('latin1'))

def one(text,a,b):
    if text.count(a)!=1:
        raise ValueError('unexpected CPPAN anchor '+repr(a))
    return text.replace(a,b)

def stage(ega,fault):
    asm=ega/'TSOFT.ASM'
    src=read(asm)
    src=one(src,'enabled_flag db 0\n','enabled_flag db 0\ncp_programmed db 0\n')
    src=one(src,'mov al,10h                ; Plantronics 320x200x16 on\n    out dx,al\n',
            'mov al,10h                ; Plantronics 320x200x16 on\n    out dx,al\n    mov cp_programmed,1\n')
    src=one(src,'    mov enabled_flag,0\n','    mov enabled_flag,0\n    mov cp_programmed,0\n')
    gate=read(HERE/'CPGATE.INC')
    if fault:gate=one(gate,'cmp shadow_device.bmFillBytes,1536','cmp shadow_device.bmFillBytes,1537')
    src=one(src,'sEnd InitSeg\n',gate+'\n'+read(HERE.parent/'CPSPLIT.INC')+'\nsEnd InitSeg\n')
    defs=ega/'TSOFT.DEF'
    t=one(read(defs),' CheckCursor @104\n',' CheckCursor @104\n CpViewportGate @530\n')
    write(asm,src)
    write(defs,t)

def do_dos(path,tools,resources,dosbox,batch,drive):
    config=path/(batch+'.conf')
    config.write_text(
        '[sdl]\noutput=surface\n[dosbox]\nmachine=cga\nmemsize=16\n'
        'working directory option=force\nworking directory default='+str(path)+'\n'
        '[cpu]\ncore=normal\ncputype=8086_prefetch\ncycles=fixed 200000\n'
        '[mixer]\nnosound=true\n[midi]\nmididevice=none\n[autoexec]\n@echo off\n'
        f'mount c "{tools}" -ro\nmount r "{path}"\nmount d "{resources}"\n{drive}\n'
    )
    env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy',HOME=str(path),PYTHONDONTWRITEBYTECODE='1')
    with (path/(batch+'.host')).open('wb') as log:
        sp.run([dosbox,'-nopromptfolder','-conf',config,'-c',drive,'-c',batch,'-c','exit'],
               cwd=path,env=env,stdout=log,stderr=log,check=True,timeout=150)

def checked(p):
    t=read(p)
    if (re.search(r'(?:error [ACL]\d+|fatal error)',t,re.I) or
            any(int(n) for n in re.findall(r'(\d+)\s+Severe\s+Errors',t))):
        raise RuntimeError(str(p))

def make_witness(w,tools,res,dosbox,source=HERE/'CPGATE.C',exports=()):
    w.mkdir()
    write(w/'CPGATE.C',read(source))
    write(w/'CPGATE.DEF','NAME CPGATE\nEXETYPE WINDOWS\nCODE PRELOAD MOVEABLE DISCARDABLE\nDATA PRELOAD MOVEABLE MULTIPLE\nHEAPSIZE 4096\nSTACKSIZE 4096\n'+('EXPORTS\n '+'\n '.join(exports)+'\n' if exports else ''))
    write(w/'CPGATE.RSP','CPGATE.OBJ\nCPGATE.EXE\nCPGATE.MAP\nC:\\LIB\\SLIBCEW.LIB C:\\LIB\\LIBW.LIB\nCPGATE.DEF\n')
    write(w/'WITNESS.BAT','@echo off\nR:\nset PATH=C:\\BIN;Z:\\;Z:\\SYSTEM\n'
        'set INCLUDE=C:\\DDK\\286\\INC;C:\\INCLUDE\n'
        'CL /nologo /c /G0 /Gw /AS /Os /W3 CPGATE.C > BUILD.LOG\n'
        'IF ERRORLEVEL 1 GOTO DONE\n'
        'LINK4 /NOE /NOD @CPGATE.RSP >> BUILD.LOG\n'
        'IF ERRORLEVEL 1 GOTO DONE\n'
        'echo PASS >> BUILD.LOG\n:DONE\nexit\n')
    do_dos(w,tools,res,dosbox,'WITNESS.BAT','R:')
    checked(w/'BUILD.LOG')
    assert read(w/'BUILD.LOG').strip().endswith('PASS')
    p=w/'CPGATE.EXE';x=bytearray(p.read_bytes());ne=int.from_bytes(x[60:64],'little')
    assert x[:2]==b'MZ' and x[ne:ne+2]==b'NE'
    x[ne+62:ne+64]=b'\x00\x03'
    p.write_bytes(x)

def build(repo,tools,dosbox,lease,out,fault=False):
    for p in (tools,out):
        if any(c in str(p) for c in '"\n\r'):
            raise ValueError('unsafe DOS mount')
    port=repo/'src/tandysw'
    base=module(port/'build.py')
    mode='320x200x16'
    out.mkdir()
    view=out/'view'
    view.mkdir()
    for n in ('BIN','LIB','INCLUDE','DDK'):
        (view/n).symlink_to(tools/n,target_is_directory=True)
    (view/'src').symlink_to(repo/'src',target_is_directory=True)
    tools=view
    r,res=base.prepare(tools,out)
    module(port/'PORT8086.PY').port(r,tools)
    module(port/'PORTDIB.PY').port(r,tools)
    module(port/'MODEPROF.PY').port(r,res,tools,mode)
    for n in ('REPCOPY88','BYTECOL','CURKEEP','OUTROWS','WIDESCAN'):
        module(port/(n+'.PY')).port(r,mode,**({'combined':True} if n=='CURKEEP' else {}))
    module(repo/'src/panxy/PATCH.PY').patch_staged(r/'EGA','colorplus')
    stage(r/'EGA',fault)
    for n in ('BLDCOR.BAT','BLDCUR.BAT'):
        p=r/n
        t=read(p).replace('SET INCLUDE=','SET INCLUDE=R:\\INC;').replace('MASM -I','MASM -LA -I')
        if n=='BLDCOR.BAT':
            t=re.sub(r',([a-z0-9]+)\.obj;',r',\1.obj,\1.lst;',t)
        write(p,t)
    with lease.open('r+b') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX)
        do_dos(r,tools,res,dosbox,'BLDCOR.BAT','R:')
        do_dos(r,tools,res,dosbox,'BLDCUR.BAT','R:')
        do_dos(r,tools,res,dosbox,'BUILD.BAT','D:')
        for p in (r/'EGA/BUILD0.LOG',r/'EGA/CURSOR.LOG',r/'EGA/LINK.LOG',res/'BUILD.LOG'):
            checked(p)
        listings=sorted((r/'EGA').glob('*.LST'))
        assert len(listings)==28,len(listings)
        module(port/'AUDIT88.PY').audit(listings)
        module(port/'REPCOPY88.PY').audit_listings(listings)
        env=dict(os.environ,TANDY_REPO=str(tools),PYTHONDONTWRITEBYTECODE='1')
        sp.run([sys.executable,res/'PACKRES.PY','build'],env=env,check=True)
        sp.run([sys.executable,res/'PACKRES.PY','attach',res/'TANDY.RES',r/'EGA/TSOFT.DRV',out/'CPPANG.DRV'],env=env,check=True)
        make_witness(out/'witness',tools,res,dosbox)
    print('Built CPPANG.DRV and CPGATE.EXE; no USER/GDI mutation entry point')

if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    for n in ('repo','tools','dosbox','lease','out'):
        ap.add_argument('--'+n,type=lambda s:Path(s).resolve(),required=True)
    ap.add_argument('--fault',action='store_true')
    build(**vars(ap.parse_args()))
