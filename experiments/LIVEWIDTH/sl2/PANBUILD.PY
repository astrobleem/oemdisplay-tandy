"""Private developer stage for Tandy SL/2 Video II viewport (not a consumer packet).

Pass an external BUILD88 toolchain view, dosbox-x, a fresh output directory
and the coordinated Windows XT emulator lock. Builds only; use disposable
SL/2 Windows 3.0 real-mode guest for the optional APPCHK entry witness.
"""
import argparse
from importlib.machinery import SourceFileLoader
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

SL=Path(__file__).resolve().parent
LIVE=SL.parent
ROOT=LIVE.parents[1]
LIB=ROOT/'src/tandysw'

def module(p):
    return SourceFileLoader('sl2_'+p.stem.lower(),str(p)).load_module()

def prepare(tools,out,mode):
    baseline=module(LIB/'build.py')
    r,res=baseline.prepare(tools,out)
    port=module(LIB/'PORT8086.PY')
    port.port(r,tools)
    dib=module(LIB/'PORTDIB.PY').port(r,tools)
    module(LIB/'MODEPROF.PY').port(r,res,tools,mode)
    for name in ['REPCOPY88','BYTECOL','CURKEEP','OUTROWS','WIDESCAN']:
        module(LIB/(name+'.PY')).port(r,mode,**({'combined':True} if name=='CURKEEP' else {}))
    for name in ('BLDCOR.BAT','BLDCUR.BAT'):
        p=r/name
        t=baseline.normalized(p).replace('SET INCLUDE=','SET INCLUDE=R:\\INC;')
        t=t.replace('MASM -I','MASM -LA -I')
        if name=='BLDCOR.BAT':
            t=re.sub(r',([a-z0-9]+)\.obj;',r',\1.obj,\1.lst;',t)
        baseline.write_dos(p,t)
    return r,res,port,dib

def render(tools,out):
    # Isolate the staged source view: never modify a supplied toolchain.
    view=out/'view'
    view.mkdir()
    for name in ('BIN','LIB','INCLUDE','DDK'):
        if os.name == 'nt':
            shutil.copytree(tools/name,view/name)
        else:
            (view/name).symlink_to(tools/name,target_is_directory=True)
    if os.name == 'nt':
        shutil.copytree(ROOT/'src',view/'src')
    else:
        (view/'src').symlink_to(ROOT/'src',target_is_directory=True)
    low=prepare(view,out/'low','320x200x16')[0]
    r,res,port,dib=prepare(view,out/'wide','640x200x4')
    p15=module(ROOT/'src/pc1512/P15PATCH.PY')
    for name in p15.MODECOL_FILES:
        shutil.copyfile(low/name,r/name)
    ega=r/'EGA';p=ega/'TSOFT.ASM'
    p.write_bytes(p15.restore_sixteen(p.read_bytes().decode('latin1'),
           (low/'EGA/TSOFT.ASM').read_bytes().decode('latin1')).encode('latin1'))
    module(ROOT/'src/tga2/T2PATCH.PY').patch_staged(ega)
    module(LIB/'OPAQUEROWS.PY').port(r)
    module(SL/'PORT.PY').patch(ega,320)
    module(SL/'SAME320.PY').stage(ega)
    module(SL/'WIDEINK.PY').stage(ega,640)
    module(SL/'PANPORT.PY').stage(ega)
    return view,r,res,port,dib

def shell(out,common):
    sh=out/'shell';sh.mkdir()
    for file in (ROOT/'examples/TSHELL').iterdir():
        if file.suffix.upper() in ('.C','.H','.BAT','.DEF','.RSP'):
            common.copy_dos(file,sh/file.name)
    for group in (ROOT/'libtandywin/LTWUI',ROOT/'src/panui/PANOWN'):
        for suffix in ('.C','.H'):
            f=group.with_suffix(suffix)
            common.copy_dos(f,sh/f.name)
    module(SL/'SHELLBASE.PY').stage(sh)
    module(LIVE/'ADAPSHELL.PY').stage_disposable_tree(sh)
    module(SL/'PANMENU.PY').stage(sh)
    return sh

def witness(out,common):
    w=out/'witness';w.mkdir()
    (w/'APPCHK.C').write_bytes(common.dos_bytes(module(SL/'PANWIT.PY').source()))
    (w/'APPCHK.DEF').write_bytes(common.dos_bytes('''NAME APPCHK
EXETYPE WINDOWS
CODE PRELOAD MOVEABLE DISCARDABLE
DATA PRELOAD MOVEABLE MULTIPLE
HEAPSIZE 2048
STACKSIZE 6144
EXPORTS
 Witness @1
'''))
    (w/'BUILD.BAT').write_bytes(common.dos_bytes(r'''@echo off
set PATH=C:\BIN;Z:\;
set INCLUDE=C:\DDK\286\INC;C:\INCLUDE
set LIB=C:\LIB;C:\DDK\286\LIB
CL /nologo /G0 /Gw /AS /W3 /Os /c APPCHK.C >BUILD.LOG
if errorlevel 1 goto done
LINK4 /NOE /NOD APPCHK.OBJ,APPCHK.EXE,,LIBW+SLIBCEW,APPCHK.DEF >>BUILD.LOG
if errorlevel 1 goto done
echo PASS >>BUILD.LOG
:done
exit
'''))
    return w

def build(tools,dosbox,out,lease):
    for path in (tools,out):
        if any(c in str(path) for c in '"\r\n'):
            raise ValueError('Invalid mount path')
    out.mkdir()
    common=module(LIVE/'BUILD.PY')
    view,r,res,port,dib=render(tools,out)
    sh=shell(out,common)
    w=witness(out,common)
    env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy',
             TANDY_REPO=str(view),HOME=str(out),PYTHONDONTWRITEBYTECODE='1')
    def dos(path,bat,drive='R:'):
        cfg=path/'BUILD.CNF'
        cfg.write_text('[sdl]\nfullscreen=false\noutput=surface\n[dosbox]\nmachine=tandy\nmemsize=16\nworking directory option=force\nworking directory default='+str(path)+'\n[cpu]\ncore=normal\ncputype=8086_prefetch\ncycles=fixed 200000\n[mixer]\nnosound=true\n[midi]\nmididevice=none\n[autoexec]\n@echo off\nmount C "'+str(view)+'"\nmount R "'+str(path)+'"\nmount D "'+str(res)+'"\nR:\n')
        with (path/(bat+'.out')).open('wb') as log:
            subprocess.run([dosbox,'-nopromptfolder','-conf',cfg,'-c',drive,'-c',bat],
                cwd=path,env=env,stdout=log,stderr=subprocess.STDOUT,check=True,timeout=210)
    with lease.open('a+b') as lock:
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
        dos(r,'BLDCOR.BAT')
        dos(r,'BLDCUR.BAT')
        dos(r,'BUILD.BAT','D:')
        for p in (r/'EGA/BUILD0.LOG',r/'EGA/CURSOR.LOG',r/'EGA/LINK.LOG',res/'BUILD.LOG'):
            common.checked(p)
        listings=sorted((r/'EGA').glob('*.LST'))
        if len(listings)!=28:raise ValueError('Incomplete listings')
        module(LIB/'AUDIT88.PY').audit(listings)
        module(LIB/'REPCOPY88.PY').audit_listings(listings)
        port.audit_link(r,dib['new_objects'])
        subprocess.run([sys.executable,res/'PACKRES.PY','build'],env=env,check=True)
        subprocess.run([sys.executable,res/'PACKRES.PY','attach',res/'TANDY.RES',
            r/'EGA/TSOFT.DRV',out/'TNDYV2.DRV'],env=env,check=True)
        for folder,name in ((sh,'TSHELL.EXE'),(w,'APPCHK.EXE')):
            dos(folder,'BUILD.BAT')
            common.checked(folder/'BUILD.LOG')
            if 'PASS' not in (folder/'BUILD.LOG').read_text():raise ValueError(name+' failed')
            common.set_win30(folder/name)
            shutil.copyfile(folder/name,out/name)
    print('Built private Video II TNDYV2.DRV / TSHELL.EXE / APPCHK.EXE. Runtime not tested by this command.')

if __name__=='__main__':
    a=argparse.ArgumentParser(description=__doc__)
    for name in ('tools','dosbox','out','lease'):
        a.add_argument('--'+name,required=True,type=Path)
    v=a.parse_args()
    build(v.tools.resolve(),v.dosbox.resolve(),v.out.resolve(),v.lease.resolve())
