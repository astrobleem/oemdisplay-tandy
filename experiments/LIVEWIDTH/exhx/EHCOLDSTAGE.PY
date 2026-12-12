"""Stage canonical HPXY XR without touching the existing source/build view."""
from pathlib import Path
import argparse
import sys
from importlib.machinery import SourceFileLoader


def load(name,path):
    return SourceFileLoader(name,str(path)).load_module()


def stage(repo,out):
    source=repo/'src'/'tandysw'
    sys.path.insert(0,str(source))
    build=load('eh_exact_core',source/'BUILD88.PY')
    out.mkdir(parents=True)
    renderer,resources=build.baseline.prepare(repo,out)
    mode='320x200x16'  # pre-XY build mode only, not output of XR patch
    load('port8086',source/'PORT8086.PY').port(renderer,repo)
    load('portdib',source/'PORTDIB.PY').port(renderer,repo)
    load('modeprof',source/'MODEPROF.PY').port(renderer,resources,repo,mode)
    load('repcopy',source/'REPCOPY88.PY').port(renderer,mode)
    load('bytecol',source/'BYTECOL.PY').port(renderer,mode)
    load('curkeep',source/'CURKEEP.PY').port(renderer,mode,combined=True)
    load('outrows',source/'OUTROWS.PY').port(renderer,mode)
    load('widescan',source/'WIDESCAN.PY').port(renderer,mode)
    load('compact',source/'COMPACT.PY').stage(renderer,resources,repo,'compact320',mode)
    load('xyoverlay',repo/'experiments'/'XYRRECT'/'XRPATCH.PY').patch(renderer,batch=False)
    port=load('ehcold',Path(__file__).with_name('EHCOLD.PY'))
    exemplar=renderer/'EGA'/'TSOFT.ASM'
    raw=exemplar.read_bytes()
    assert port.variant(raw,False)==raw
    with (out/'FIXED.ASM').open('xb') as f:
        f.write(port.variant(raw,True))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('repo',type=Path)
    p.add_argument('out',type=Path)
    a=p.parse_args()
    stage(a.repo.resolve(),a.out.resolve())
