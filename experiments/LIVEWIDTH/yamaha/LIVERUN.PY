"""Run isolated stock Windows 3.0 /R B800 layout observation and owned transaction."""
import argparse, zipfile
from importlib.machinery import SourceFileLoader
from pathlib import Path
HERE=Path(__file__).resolve().parent
cold=SourceFileLoader("yb_cold",str(HERE/"WINRUN.PY")).load_module()
stage=SourceFileLoader("yb_stage",str(HERE/"YLSTAGE.PY")).load_module()
def obs(out,fixed):
    lines=(out/"YAMTEST.LOG").read_text().splitlines()
    main=[x for x in lines if not x.startswith("OBS ")]
    assert main==[x+"=1" for x in "ONLY_TEST_SHELL NATIVE DESKTOP GDI_STOCK USER_STOCK DC_STOCK FONT CURSOR_BOUNDS PASS".split()],lines
    expect=["FONT_H=8","FONT_ASC=7",f"CAPS_W={240 if fixed else 480}",f"CAPS_H={180 if fixed else 360}",
            "USER_FULLSCREEN_X_DIFF=0","USER_FULLSCREEN_Y_DIFF=16","USER_VIEW_ALIASES=0","USER_VIEW_EQUAL=1"]
    assert all("OBS "+row in lines for row in expect),lines
    print(f"Yamaha {'fixed' if fixed else 'full'} stock observation:\n"+"\n".join(lines))
def verify(out,fixed):
    lines=(out/"YAMTEST.LOG").read_text().splitlines()
    main=[s for s in lines if not s.startswith("OBS ")]
    checks="OWNED_SHELL IDENTITY PROFILE NATIVE_B800 FONT_PRESENT EXACT_FONT_METRICS BOOT_SHAPE BAD_PAIR_REFUSED BAD_ORIGIN_REFUSED OWNED_EDIT".split()
    if not fixed:checks+="HEIGHT_ONLY_REFUSED WIDTH_ONLY_REFUSED HIDDEN_RESTORE_REFUSED".split()
    checks+="CUSTOM_CURSOR_REFUSED CUSTOM_CURSOR_KEPT APP_CLIP_REFUSED SAVED_DC_REFUSED SAVED_DC_KEPT RAW_HOLE_REFUSED RAW_HOLE_KEPT WATCH_HOME".split()
    if not fixed:checks.append("WATCH_FAR")
    checks+=("RAW_BEFORE REACHED_TARGET TARGET_CURSOR RETURN_RESTORED ROUND_TRIP RAW_AFTER_NORMAL "
             "FORCED_REACHED_TARGET FORCED_TARGET_CURSOR FORCED_POST_TARGET_FAILURE ROLLBACK_RESTORED FORCED_ERROR RAW_AFTER_FORCED "
             "PREEXISTING_WINDOW PASS").split()
    assert main==[x+"=1" for x in checks],lines
    shapes=[s for s in lines if s.startswith(("OBS USER_RAW_X=","OBS USER_RAW_Y="))]
    full=(320,400);small=(160,200)
    before=small if fixed else full
    other=full if fixed else small
    pairs=[before,before,before,before,before,before,before,before,other,before,before,other,before]
    assert shapes==[s for w,h in pairs for s in (f"OBS USER_RAW_X={w}",f"OBS USER_RAW_Y={h}")],shapes
    # This original USER keeps the existing 125-pixel minimum tracking
    # width for the overlapped fixture; the 110 request is not realized.
    if not fixed:assert "OBS HIDDEN_FIXTURE=80,100,205,166" in lines,lines
    a,m,z=[(out/("BASE"+str(i)+".BIN")).read_bytes() for i in range(3)]
    assert len(a)==16384 and a==m==z
    assert (a[0]>>4==9 if not fixed else a[8192+99*80+79]&15==12)
    counts=[]
    for pre in ("CUR","FOR"):
        a,m,z=[(out/(pre+str(i)+".BIN")).read_bytes() for i in range(3)]
        assert len(a)==len(m)==len(z)==16384 and a==z
        diff=[(2*(i%8192%80),2*(i%8192//80)+(i//8192)) for i,(p,q) in enumerate(zip(a,m)) if p!=q]
        assert len(diff)>=8 and all(14<=x<54 and 14<=y<55 for x,y in diff),diff
        counts.append(len(diff))
    print(f"Yamaha {'fixed' if fixed else 'full'} owned: {len(checks)} checks, {len(pairs)} exact USER shapes, "
          f"rollback reproduced all 16 KiB, correct cursor footprint {counts}, and clean BIOS/DOS return.")

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for n in ("tools","dosbox","lease","out","emu","roms","seed","mtools","windows","packet","driver"):
        p.add_argument("--"+n,type=lambda s:Path(s).resolve(),required=True)
    p.add_argument("--only",choices=("fixed","full"))
    p.add_argument("--observe",action="store_true")
    p.add_argument("--layout-proof",type=lambda s:Path(s).resolve())
    a=p.parse_args();a.out.mkdir()
    source=a.out/"YAMTEST.C"
    stage.witness(source,"YLOBS.C" if a.observe else "YLTEMP.C")
    exe,check=cold.build(a,a.out/"build",source)
    if not a.observe:
        if not a.layout_proof:p.error("a complete read-only observation of both cold shapes is required")
        for name in ("fixed","full"):
            prior=a.layout_proof/name
            assert (prior/"YAMWIN.DRV").read_bytes()==a.driver.read_bytes(),name
            assert (prior/"DOS.OK").read_bytes().startswith(b"EXITED"),name
            assert (prior/"TEXT.OK").read_bytes().startswith(b"MODE3"),name
            obs(prior,name=="fixed")
    with zipfile.ZipFile(a.packet) as z:
        files={n:z.read(n) for n in ("CGA.GR2","XTCSYS.FON","XTCFIX.FON","XTCOEM.FON")}
    for name in ("fixed","full"):
        if not a.only or a.only==name:
            cold.run(a,a.out/name,exe,check,files,name=="fixed",verify_run=obs if a.observe else verify,
                     extra=tuple(pre+str(i)+".BIN" for pre in ("BASE","FOR") for i in range(3)),txn=not a.observe)
if __name__=="__main__":main()
