"""Run the sole-task ColorPlus two-axis mutation and rollback witness."""
import argparse
from importlib.machinery import SourceFileLoader
from pathlib import Path
import re

HERE=Path(__file__).resolve().parent
base=SourceFileLoader('cp_txn_run',str(HERE.parent/'win-preflight/RUNWIN.PY')).load_module()
old_stage=base.stage

def stage(a):
    m=old_stage(a)
    # No Program Manager, TStart or other app can own windows/DCs here.
    for file,key,value in [('SYSTEM.INI','shell',r'C:\CPGATE.EXE'),('WIN.INI','run','')]:
        p=a.out/file
        raw=p.read_bytes()
        s,n=re.subn(rb'^'+key.encode()+rb'=.*?\r?$',lambda match:key.encode()+b'='+value.encode()+b'\r',raw,count=1,flags=re.I|re.M)
        assert n==1,key
        p.write_bytes(s)
        m('mcopy','-o',p,'::WINDOWS/'+file)
    return m

def verify(out,unused):
    log=(out/'CPGATE.LOG').read_bytes().decode('ascii').splitlines()
    obs=[x for x in log if x.startswith('OBS ')]
    log=[x for x in log if not x.startswith('OBS ')]
    keys=('OWNED_SHELL IDENTITY START_SIZE WRONG_PAIR OUTSIDE_SETUP OUTSIDE_NORMAL_REFUSED HIDDEN_SETUP HIDDEN_RESTORE_REFUSED '
      'APP_CLIP_REFUSED OWN_SAVED_DC_REFUSED OWN_SAVED_DC_KEPT WATCH_PIXELS FAR RAW_BEFORE '
      'REACHED_FIXED EXIT_RESTORED ROUNDTRIP FORCED_REACHED_FIXED ROLLBACK_RESTORED FORCED_ROLLBACK '
      'RAW_AFTER WINDOW_KEPT PASS').split()
    assert log==[k+'=1' for k in keys],log
    assert not any(x.startswith('OBS USER_FAIL=') for x in obs),obs
    pairs=[(640,400),(640,400),(640,400),(640,400),(320,200),(640,400),
           (640,400),(320,200),(640,400)]
    shapes=[x for x in obs if x.startswith(('OBS USER_RAW_X=','OBS USER_RAW_Y='))]
    assert shapes==[s for w,h in pairs for s in (f'OBS USER_RAW_X={w}',f'OBS USER_RAW_Y={h}')],shapes
    assert 'OBS OUTSIDE_FIXTURE=130,160,270,235' in obs
    assert 'OBS HIDDEN_FIXTURE=130,160,270,235' in obs
    a=(out/'CPBEFORE.BIN').read_bytes();b=(out/'CPAFTER.BIN').read_bytes()
    assert len(a)==32768 and a==b
    assert ((a[0]>>6)&3,(a[0x4000]>>6)&3)==(0,3)
    assert (out/'DOS.OK').read_text().strip()=='EXITED'
    print('Win3 sole-task two-axis round trip, matching held/fresh clips, one forced post-stage restore; no aperture change and DOS returned.')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('repo','box','roms','config','lease','windows','shell','tsui','seed','build','out'):
        p.add_argument('--'+n,type=lambda s:Path(s).resolve(),required=True)
    p.set_defaults(expected=7)
    base.stage=stage;base.verify=verify
    base.run(p.parse_args())
