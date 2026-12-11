"""Cold-boot a single CPPAN lab binary in fixed or full geometry."""
import argparse
from importlib.machinery import SourceFileLoader
from pathlib import Path

HERE=Path(__file__).resolve().parent
base=SourceFileLoader('cp_boot_run',str(HERE.parent/'win-preflight/RUNWIN.PY')).load_module()
orig_stage=base.stage

def stage(a):
    m=orig_stage(a)
    if a.option is not None:
        ini=a.out/'WIN.INI'
        data=ini.read_bytes()
        assert b'[colorplus viewport]' not in data.lower()
        ini.write_bytes(data.rstrip()+f'\r\n\r\n[ColorPlus viewport]\r\nFixed={a.option}\r\n'.encode('ascii'))
        m('mcopy','-o',ini,'::WINDOWS/WIN.INI')
    # Ensure the same artifact (not another fixed driver) was installed.
    assert m('mtype','::WINDOWS/SYSTEM/CPPANG.DRV')==(a.build/'CPPANG.DRV').read_bytes()
    return m

def verify(out,w):
    assert w in (320,640),w
    fixed=w==320
    log=(out/'CPGATE.LOG').read_bytes().decode('ascii').splitlines()
    head=['WIDTH='+str(w),'HEIGHT='+str(200 if fixed else 400)]
    checks='IDENTITY NATIVE_CGA_TIMING_BASE SPLIT_MAP FIRST_BAND SECOND_BAND INVALID_ROW HELD_CLIP HELD_CUSTOM_CLIP RESTORE_CLIP HOME FIRST_BAND_INK RAW_BEFORE'.split()
    checks+=('FIXED_OUTSIDE FIXED_NO_PAN' if fixed else 'SECOND_BAND_INK FULL_FAR_PAN').split()
    checks+='RAW_AFTER FRESH_CLIP HELD_RETAINED HOME_AGAIN PASS'.split()
    assert log==head+[t+'=1' for t in checks],log
    before=(out/'CPBEFORE.BIN').read_bytes()
    after=(out/'CPAFTER.BIN').read_bytes()
    assert len(before)==len(after)==32768
    assert (before[0x3f3f]&3,before[0x7f3f]&3)==(2,1)
    if fixed:assert before==after
    else:assert ((after[0]>>6)&3,(after[0x4000]>>6)&3)==(0,3)
    assert (out/'DOS.OK').read_text().strip()=='EXITED'
    print(w,len(checks),'native split-backing, held clipping and presenter checks; DOS returned.',flush=True)

if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    for n in ('repo','box','roms','config','lease','windows','shell','tsui','seed','build','out'):
        ap.add_argument('--'+n,type=lambda s:Path(s).resolve(),required=True)
    ap.add_argument('--option',type=int)
    a=ap.parse_args();a.expected=320 if a.option==1 else 640
    base.stage=stage;base.verify=verify
    base.run(a)
