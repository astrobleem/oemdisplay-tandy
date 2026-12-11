"""Build source-only Olivetti PC1 B000 renderer variants for isolated labs."""
import argparse
import fcntl
import io
import os
from pathlib import Path
import re
import subprocess
import sys
import tarfile
from importlib.machinery import SourceFileLoader

HERE=Path(__file__).resolve().parent
REPO=HERE.parents[1]
TANDY=HERE.parent/'LIVEWIDTH'
COMMON=SourceFileLoader('public_livewidth',str(TANDY/'BUILD.PY')).load_module()

def build(tools,dosbox,lease,out,profile):
    for path in (tools,out):
        if any(c in str(path) for c in ('"', '\r', '\n')):
            raise ValueError(f'Unsafe DOS mount path: {path}')
    out.mkdir()
    legacy=out/'legacy'
    legacy.mkdir()
    # Use the same original historical renderer as the public live-width
    # builder. The period tools and emulator are external inputs.
    src=subprocess.check_output(['git','-C',REPO,'archive',COMMON.BASELINE,'src/tandysw'])
    with tarfile.open(fileobj=io.BytesIO(src)) as archive:
        for item in archive.getmembers():
            path=Path(item.name)
            if item.isfile() and path.parts[:2]==('src','tandysw') and '..' not in path.parts:
                target=legacy/path
                target.parent.mkdir(parents=True,exist_ok=True)
                target.write_bytes(archive.extractfile(item).read())
    for name in ('BIN','DDK','LIB'):
        (legacy/name).symlink_to(tools/name,target_is_directory=True)
    baseline=legacy/'src/tandysw'
    renderer,res=COMMON.module(baseline/'build.py').prepare(legacy,out)
    COMMON.module(baseline/'PORT8086.PY').port(renderer,legacy)
    COMMON.module(baseline/'PORTDIB.PY').port(renderer,legacy)
    log=renderer/'BLDCOR.BAT'
    log.write_bytes(COMMON.dos_bytes(log.read_text().replace('SET INCLUDE=',r'SET INCLUDE=R:\INC;')))
    for name in ('TSOFT.ASM','TCURSOR.ASM','TSOFT.DEF','TSOFT.LNK'):
        COMMON.copy_dos(TANDY/'driver'/name,renderer/'EGA'/name)
    COMMON.copy_dos(TANDY/'driver/MODELIVE.BAT',renderer/'MODELIVE.BAT')
    COMMON.module(HERE/'PORT.PY').stage(renderer)
    if profile!='ordinary':
        COMMON.module(HERE/'pan/PORTW.PY').stage(renderer,profile=='pan-owned')
    header=('[sdl]\nfullscreen=false\noutput=surface\n[dosbox]\nmachine=tandy\nmemsize=16\n'
            '[cpu]\ncore=normal\ncputype=386\ncycles=max\n[mixer]\nnosound=true\n[midi]\nmididevice=none\n'
            f'[autoexec]\nmount C "{tools}" -ro\nmount R "{renderer}"\nmount D "{res}"\n')
    with lease.open('r+b') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX)
        for name,steps in [('core','R:\nBLDCOR'),('live','R:\nMODELIVE'),('resources','D:\nBUILD')]:
            cfg=out/(name+'.conf')
            cfg.write_text(header+steps+'\n',encoding='ascii')
            COMMON.emulator(dosbox,cfg,out/(name+'-host.log'))
    for path in (renderer/'EGA/BUILD0.LOG',renderer/'EGA/MODE.LOG',res/'BUILD.LOG'):
        COMMON.checked(path)
    if profile!='ordinary':
        maptext=(renderer/'EGA/TSOFT.MAP').read_text()
        if not re.search(r'(?m)^ [0-9A-F]+:0000 +09600H +_SHADOW +DATA\s*$',maptext):
            raise RuntimeError('PC1 pan expected exactly 38400 bytes of linked planar backing')
    env=dict(os.environ,TANDY_REPO=str(legacy))
    subprocess.run([sys.executable,res/'PACKRES.PY','build'],env=env,check=True)
    subprocess.run([sys.executable,res/'PACKRES.PY','attach',res/'TANDY.RES',
                    renderer/'EGA/TSOFT.DRV',out/'LIVE-RAW.DRV'],env=env,check=True)
    finish(out)
    print('Built PC1 B000',profile,'renderer only; no TStart or WINVIEW controller.')

def finish(out):
    g=COMMON.module(REPO/'tools/RESUI/GRAPHICS.PY')
    # All qualified PC1 profiles use the compact cursor resource, including
    # the panning variant. This does not change the renderer's save-under.
    (out/'LIVE.DRV').write_bytes(g.driver((out/'LIVE-RAW.DRV').read_bytes(),320,preserve_cursor=False))
    (out/'TSUI7.FON').write_bytes(COMMON.module(REPO/'tools/RESUI/TSUI7.PY').build())

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('tools','dosbox','lease','out'):
        p.add_argument('--'+name,type=lambda s:Path(s).resolve(),required=True)
    p.add_argument('--profile',choices=('ordinary','pan-cold','pan-owned'),required=True)
    build(**vars(p.parse_args()))
