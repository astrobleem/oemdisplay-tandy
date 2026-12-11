"""Run one PCjr driver at both guarded cold profiles and rejected input fallback."""
import argparse
from importlib.machinery import SourceFileLoader
from pathlib import Path
import zipfile

HERE=Path(__file__).resolve().parent
layout=SourceFileLoader("jr_layout_host",str(HERE/"LAYOUT.PY")).load_module()

def verify(log,width):
    h=200 if width==320 else 400
    rows=[f"WIDTH={width}",f"HEIGHT={h}","SAME_SPLIT_DRIVER=1","EXACT_PCJR_MODE_PAGE=1",
          "EMITTED_DESCRIPTORS_AND_FIRST_BAND=1","ACTUAL_SECOND_BAND=1","INVALID_READS_REFUSED=1",
          "ACTIVE_HELD_DESCRIPTOR=1","HELD_CUSTOM_CLIP=1","RESTORE_HELD_CLIP=1",
          "HOME_QUERY=1","DIB_SEAM=1","FIRST_BAND_NATIVE_INK=1"]
    if width==320:
        rows+=["FIXED_HIDDEN_BAND_UNCHANGED=1","FIXED_OUTSIDE_INERT=1","FIXED_PAN_REFUSED=1"]
    else:
        rows+=["FULL_DIB_BOTH_BANDS=1","SECOND_BAND_NATIVE_INK=1","FULL_FAR_PAN=1"]
    rows+=["FRESH_CLIP=1","HELD_RETAINED=1","FINAL_ORIGIN=1","PASS=1"]
    assert log==rows,log
    return len(rows)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for n in ("tools","dosbox","lease","out","driver","windows","packet"):
        p.add_argument("--"+n,type=lambda s:Path(s).resolve(),required=True)
    p.add_argument("--only",choices=("fixed","full","invalid"))
    a=p.parse_args()
    a.out.mkdir()
    witness=layout.build(a,a.out/"build",HERE/"JRBCHECK.C",export=False)
    payload=a.driver.read_bytes()
    with zipfile.ZipFile(a.packet) as z:
        files={n.split("/")[-1]:z.read(n) for n in z.namelist() if n.startswith("JRPAN/")}
    for name,width,option in [("fixed",320,1),("full",640,None),("invalid",640,77)]:
        if a.only and a.only!=name: continue
        out=a.out/name
        log=layout.run(a,out,files,payload,witness,width,False,profile=option)
        assert (out/"CROOT/WINDOWS/SYSTEM/PCLIVE.DRV").read_bytes()==payload
        print(name,verify(log,width),"exact rows, original guard held and DOS restored")
if __name__=="__main__":main()
