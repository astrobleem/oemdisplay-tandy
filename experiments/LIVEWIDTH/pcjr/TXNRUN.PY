"""Run owned-shell coherent PCjr fixed/full and forced-rollback witness."""
import argparse
from importlib.machinery import SourceFileLoader
from pathlib import Path
import zipfile
HERE=Path(__file__).resolve().parent
txn=SourceFileLoader("jr_stage_tx",str(HERE/"PANTXN.PY")).load_module()
layout=SourceFileLoader("jr_layout",str(HERE/"LAYOUT.PY")).load_module()

def verify(out,lines):
    obs=[s for s in lines if s.startswith("OBS ")]
    main=[s for s in lines if not s.startswith("OBS ")]
    checks=("OWNED_SHELL IDENTITY ACTUAL_PCJR_PAGE START_SIZE WRONG_PAIR EDIT_CREATED "
            "OUTSIDE_SETUP OUTSIDE_NORMAL_REFUSED HIDDEN_SETUP HIDDEN_RESTORE_REFUSED "
            "APP_CLIP_REFUSED OWN_SAVED_DC_REFUSED OWN_SAVED_DC_KEPT RAW_CLIP_REFUSED RAW_CLIP_KEPT "
            "WATCH_PIXELS FAR RAW_BEFORE REACHED_FIXED EXIT_RESTORED ROUNDTRIP RAW_AFTER_NORMAL FORCED_REACHED_FIXED "
            "ROLLBACK_RESTORED FORCED_ROLLBACK RAW_AFTER WINDOW_KEPT PASS").split()
    assert main==[s+"=1" for s in checks],lines
    assert not any(s.startswith("OBS USER_FAIL=") for s in obs),obs
    shapes=[s for s in obs if s.startswith(("OBS USER_RAW_X=","OBS USER_RAW_Y="))]
    full=(640,400);small=(320,200)
    pairs=[full,full,full,full,full,small,full,full,small,full]
    assert shapes==[s for w,h in pairs for s in (f"OBS USER_RAW_X={w}",f"OBS USER_RAW_Y={h}")],shapes
    assert "OBS OUTSIDE_FIXTURE=130,160,270,235" in obs
    assert "OBS HIDDEN_FIXTURE=130,160,270,235" in obs
    a=(out/"JRBEFORE.BIN").read_bytes()
    m=(out/"JRMID.BIN").read_bytes()
    b=(out/"JRAFTER.BIN").read_bytes()
    assert len(a)==32768 and a==m==b and a[0]>>4==9
    print(f"PCjr owned Win3: {len(main)} checks, {len(pairs)} exact shape observations, whole aperture unchanged after rollback, DOS return.")

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for n in ("tools","dosbox","lease","out","driver","windows","packet"):
        p.add_argument("--"+n,type=lambda s:Path(s).resolve(),required=True)
    a=p.parse_args()
    a.out.mkdir()
    source=a.out/"JRMERGE.C"
    txn.witness(source)
    witness=layout.build(a,a.out/"build",source)
    with zipfile.ZipFile(a.packet) as z:
        files={n.split("/")[-1]:z.read(n) for n in z.namelist() if n.startswith("JRPAN/")}
    out=a.out/"owned"
    log=layout.run(a,out,files,a.driver.read_bytes(),witness,640,False,owned=True)
    verify(out/"CROOT",log)
if __name__=="__main__":main()
