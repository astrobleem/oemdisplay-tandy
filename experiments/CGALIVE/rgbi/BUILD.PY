"""Build the IBM CGA text-raster viewport lab against Windows XT e7603df3.
The external DDK + toolchain mount must be a read-only dependency view.
No guest OS, tools, or DDK materials are included.
"""
import argparse
import fcntl
from importlib.machinery import SourceFileLoader
import os
from pathlib import Path
import re
import subprocess as sp
import sys

HERE=Path(__file__).resolve().parent

def module(p):
    return SourceFileLoader('cg'+p.stem.lower(),str(p)).load_module()

def read(p):
    return p.read_bytes().decode('latin1').replace('\r\n','\n')

def write(p,s):
    p.write_bytes(s.replace('\r\n','\n').replace('\n','\r\n').encode('latin1'))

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

def make_witness(w,tools,res,dosbox,source=HERE/'CGCHECK.C',exports=(),panui=None,keys=False):
    w.mkdir()
    write(w/'CGLOCK.H',read(HERE/'CGLOCK.H'))
    write(w/'CGCHECK.C',read(source))
    objects='CGCHECK.OBJ'
    cc='CL /nologo /c /G0 /Gw /AS /Os /W3'
    if panui:
        for k in ('CGOWNER.H','CGOWNWIN.H'):
            write(w/k,read(HERE/k))
        for k in ('PANTGT.H','PANTGT.C','PANCMD.H'):
            write(w/k,read(panui/k))
        objects+=' PANTGT.OBJ'
        cc+=' /DCG_OWNER_TRIAL'
        if keys:
            for k in ('CGKEY.H','CGKEYWIN.H','CGKEYRUN.H'):
                write(w/k,read(HERE/k))
            cc+=' /DCG_KEY_TRIAL'
        cc+=' CGCHECK.C PANTGT.C'
    else:cc+=' CGCHECK.C'

    write(w/'CGCHECK.DEF','NAME CGCHECK\nEXETYPE WINDOWS\nCODE PRELOAD MOVEABLE DISCARDABLE\nDATA PRELOAD MOVEABLE MULTIPLE\nHEAPSIZE 4096\nSTACKSIZE 4096\n'+('EXPORTS\n '+'\n '.join(exports)+'\n' if exports else ''))
    write(w/'CGCHECK.RSP',objects+'\nCGCHECK.EXE\nCGCHECK.MAP\nC:\\LIB\\SLIBCEW.LIB C:\\LIB\\LIBW.LIB\nCGCHECK.DEF\n')
    write(w/'WITNESS.BAT','@echo off\nR:\nset PATH=C:\\BIN;Z:\\;Z:\\SYSTEM\n'
        'set INCLUDE=C:\\DDK\\286\\INC;C:\\INCLUDE\n'
        +cc+' > BUILD.LOG\n'
        'IF ERRORLEVEL 1 GOTO DONE\n'
        'LINK4 /NOE /NOD @CGCHECK.RSP >> BUILD.LOG\n'
        'IF ERRORLEVEL 1 GOTO DONE\n'
        'echo PASS >> BUILD.LOG\n:DONE\nexit\n')
    do_dos(w,tools,res,dosbox,'WITNESS.BAT','R:')
    checked(w/'BUILD.LOG')
    assert read(w/'BUILD.LOG').strip().endswith('PASS')
    p=w/'CGCHECK.EXE';x=bytearray(p.read_bytes());ne=int.from_bytes(x[60:64],'little')
    assert x[:2]==b'MZ' and x[ne:ne+2]==b'NE'
    x[ne+62:ne+64]=b'\x00\x03'
    p.write_bytes(x)

def build(repo,tools,dosbox,lease,out,owned=False,owner=False,keys=False):
    if not __debug__:raise RuntimeError('build validation requires assertions')
    for p in (tools,out):
        if any(c in str(p) for c in '"\n\r'):
            raise ValueError('unsafe DOS mount')
    port=repo/'src/tandysw'
    cga=repo/'src/cga'
    out.mkdir()
    view=out/'view';view.mkdir()
    for n in ('BIN','LIB','INCLUDE','DDK'):
        (view/n).symlink_to(tools/n,target_is_directory=True)
    (view/'src').symlink_to(repo/'src',target_is_directory=True)
    tools=view
    stage=SourceFileLoader('STAGECGA',str(cga/'STAGECGA.PY')).load_module()
    mode='160x100x16pan'
    r,res,_=stage.pipeline(view,out,mode)
    stage.finish(mode,r,res)
    module(HERE/'PORT.PY').adapt(stage,r,owned)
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
        sp.run([sys.executable,res/'PACKRES.PY','attach',res/'TANDY.RES',r/'EGA/TSOFT.DRV',out/'CGVIEW.DRV'],env=env,check=True)
        if owner:make_witness(out/'witness',tools,res,dosbox,HERE/'CGTXN.C',('TestWnd @1','OwnerWnd @2'),repo/'src/panui',keys)
        elif owned:make_witness(out/'witness',tools,res,dosbox,HERE/'CGTXN.C',('TestWnd @1',))
        else:make_witness(out/'witness',tools,res,dosbox)
    print('Built CGVIEW.DRV and CGCHECK.EXE; '+('sole-task test' if owned else 'no USER/GDI mutation entry point'))

if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    for n in ('repo','tools','dosbox','lease','out'):
        ap.add_argument('--'+n,type=lambda s:Path(s).resolve(),required=True)
    ap.add_argument('--owned',action='store_true',help='Add the isolated Win3 shell and its private geometry actuator')
    ap.add_argument('--owner',action='store_true',help='Exercise the sole mode-aware geometry/panning owner in the private shell')
    ap.add_argument('--keys',action='store_true',help='Add native polled-key rearm witness')
    a=ap.parse_args()
    if a.keys:a.owner=True
    if a.owner:a.owned=True
    build(**vars(a))
