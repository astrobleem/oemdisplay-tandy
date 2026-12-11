"""Read-only stock Program Manager PCjr layout observation and negative case."""
import argparse
import fcntl
from importlib.machinery import SourceFileLoader
from pathlib import Path
import shutil
import zipfile

HERE=Path(__file__).resolve().parent
base=SourceFileLoader("jr_witness_host",str(HERE/"PANWIT.PY")).load_module()
def build(a,out,source=None,export=True):
    out.mkdir()
    shutil.copyfile(source or HERE/"JRLAY.C",out/"JRLAY.C")
    base.put(out/"JRLAY.DEF",'''NAME JRLAY
EXETYPE WINDOWS
CODE PRELOAD MOVEABLE DISCARDABLE
DATA PRELOAD MOVEABLE MULTIPLE
HEAPSIZE 4096
STACKSIZE 6144
'''+('EXPORTS\n TestWnd @1\n' if export else ''))
    base.put(out/"RUN.BAT",r'''@echo off
set path=T:\BIN;Z:\
set include=T:\DDK\286\INC;T:\INCLUDE
set lib=T:\LIB;T:\DDK\286\LIB
CL /nologo /c /G0 /Gw /AS /Od /W3 JRLAY.C > BUILD.LOG
IF ERRORLEVEL 1 GOTO DONE
LINK4 /NOE /NOD JRLAY.OBJ,JRLAY.EXE,,LIBW+SLIBCEW,JRLAY.DEF >> BUILD.LOG
IF ERRORLEVEL 1 GOTO DONE
ECHO PASS >> BUILD.LOG
:DONE
EXIT
''')
    with a.lease.open("rb") as lock:
        fcntl.flock(lock,fcntl.LOCK_EX)
        base.guest(a.dosbox,base.cfg(out,"cga",out,mount=a.tools),60)
    image=bytearray((out/"JRLAY.EXE").read_bytes())
    ne=int.from_bytes(image[60:64],"little")
    assert image[ne:ne+2]==b"NE" and (out/"BUILD.LOG").read_text().strip().endswith("PASS")
    image[ne+62:ne+64]=b"\0\3"
    return bytes(image)

def run(a,out,files,drv,witness,width,wrong_page,trial=False,profile=None,owned=False):
    out.mkdir()
    c=out/"CROOT";c.mkdir()
    w=c/"WINDOWS";shutil.copytree(a.windows,w)
    (w/"TEMP").mkdir(exist_ok=True)
    for name in ("JRGRAB.GR2","XTESYS.FON","XTEOEM.FON","XTEFIX.FON"):
        (w/"SYSTEM"/name).write_bytes(files[name])
    (w/"SYSTEM/PCLIVE.DRV").write_bytes(drv)
    (c/"JRLAY.EXE").write_bytes(witness)
    (c/"JRGUARD.COM").write_bytes(files["JRGUARD.COM"])
    for k,v in [("shell",r"C:\JRLAY.EXE" if owned else "PROGMAN.EXE"),("display.drv","PCLIVE.DRV"),
                ("286grabber","JRGRAB.GR2"),("mouse.drv","NOMOUSE.DRV"),
                ("fonts.fon","XTESYS.FON"),("fixedfon.fon","XTEFIX.FON"),("oemfonts.fon","XTEOEM.FON")]:
        base.setini(w/"SYSTEM.INI",k,v)
    for k,v in [("load",""),("run","" if owned else r"C:\JRLAY.EXE"),("BorderWidth","1")]:
        base.setini(w/"WIN.INI",k,v)
    if profile is not None:
        init=w/"WIN.INI"
        base.put(init,init.read_text(encoding="latin1")+f"\n[PCjr viewport]\nFixed={profile}\n")
    h=200 if width==320 else 400
    base.put(c/"JRLAY.INI",f"[Test]\nWidth={width}\nHeight={h}\nWrongPage={int(wrong_page)}\nTrial={int(trial)}\n")
    base.put(c/"RUN.BAT",r'''@echo off
C:\JRGUARD.COM > C:\GUARD.TXT
IF ERRORLEVEL 1 GOTO FAIL
SET PATH=C:\WINDOWS;C:\WINDOWS\SYSTEM;Z:\
SET TEMP=C:\WINDOWS\TEMP
CD \WINDOWS
WIN /R > C:\WINLOG.TXT
ECHO DOS_RETURN > C:\RETURN.OK
GOTO END
:FAIL
ECHO GUARD_FAILED > C:\DENY.OK
:END
EXIT
''')
    with a.lease.open("rb") as lock:
        fcntl.flock(lock,fcntl.LOCK_EX)
        base.guest(a.dosbox,base.cfg(out,"pcjr",c),90)
    assert "held by a DOS system block" in (c/"GUARD.TXT").read_text()
    assert (c/"RETURN.OK").read_text().strip()=="DOS_RETURN"
    return (c/"JRLAY.LOG").read_text().splitlines()

def verify(log,w,bad,trial=False):
    h=200 if w==320 else 400
    head=[f"WIDTH={w}",f"HEIGHT={h}","ACTIVE_PROGMAN=1","BIOS_CONVENTIONAL_640=1",
        "NATIVE_MODE_09=1","ORIGINAL_CPU_CRT_PAGE=1","DESKTOP=1","GDI=1","GDI_WRONG_HEIGHT_REFUSED=1"]
    names=["RAW_X","RAW_Y","FULL_X","FULL_Y","PUBLIC_FULL_X","PUBLIC_FULL_Y","DIM_X","DIM_Y",
           "MAX_X","MAX_Y","TRACK_X","TRACK_Y","FX","FY","CLIP_R","CLIP_B"]
    vals=(w,h,w,h-16,w,h-16,w,h,w+4,h+4,w+4,h+4,2,2,w,h)
    user=[f"OBS USER_{name}={val}" for name,val in zip(names,vals)]
    exact=head+user+["USER=1","OBS USER_FAIL=8","USER_WRONG_HEIGHT_REFUSED=1","MATCHING_READINESS=1"]
    if w==640:
        if trial: exact+=["PREPARE_ORIGIN_MARKERS=1"]
        exact+=["PAN_NONZERO=1","NONZERO_GDI=1"]+user+["NONZERO_USER=1"]
        if trial:
            exact+=["MATCHED_TRIAL=1","INVALID_OP_REFUSED=1","FORCED_DESCRIPTOR_REFUSAL=1",
                    "FIXED_VIEW_AND_RESTORED=1","OLD_ORIGIN_RESTORED=1","HELD_CLIP_UNCHANGED=1",
                    "HELD_GDI_UNCHANGED=1"]+user+["USER_LAYOUT_UNCHANGED=1"]
        exact+=(["WRONG_CPU_PAGE_REFUSED=1","WRONG_PAGE_MOVE_REFUSED=1","UNCHANGED_ORIGIN=1","BDA_RESTORED=1","PAGE_BYTES_UNCHANGED=1"]
                if bad else ["PAN_HOME=1"])
    exact+=["NORMAL_FITS=1","OBS HEIGHT_ONLY_RECT=130,160,270,235","HEIGHT_ALONE_REFUSED=1",
            "PLACE_IDENTITY=1","HIDDEN_MAXIMIZED=1","HIDDEN_RESTORE_REFUSED=1",
            "OBS HIDDEN_TEST_NORMAL=130,110,270,185","OBS HIDDEN_TEST_SAVED=130,110,270,185",
            "HIDDEN_SAFE_ACCEPTED=1","LATE_PLACEMENT_REFUSED=1","PROGMAN_UNCHANGED=1","PASS=1"]
    assert log==exact,log
    print(f"{w}x{h} stock Program Manager: {len(exact)} exact observations (wrong-page fixture={bad}); DOS restored")

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for n in ("tools","dosbox","lease","out","driver","windows","packet"):
        p.add_argument("--"+n,type=lambda s:Path(s).resolve(),required=True)
    p.add_argument("--badpage",type=lambda s:Path(s).resolve(),help="Optional isolated wrong-BIOS-page fixture")
    p.add_argument("--badpage-only",action="store_true")
    p.add_argument("--trial",type=lambda s:Path(s).resolve(),help="Optional driver-local descriptor trial")
    p.add_argument("--trial-only",action="store_true")
    a=p.parse_args()
    if a.badpage_only and not a.badpage: p.error("--badpage-only requires --badpage")
    if a.trial_only and not a.trial: p.error("--trial-only requires --trial")
    a.out.mkdir()
    witness=build(a,a.out/"build")
    with zipfile.ZipFile(a.packet) as z:
        files={n.split("/")[-1]:z.read(n) for n in z.namelist() if n.startswith("JRPAN/")}
    if not (a.badpage_only or a.trial_only):
        verify(run(a,a.out/"fixed",files,files["TNDYJR.DRV"],witness,320,False),320,False)
        verify(run(a,a.out/"wide",files,a.driver.read_bytes(),witness,640,False),640,False)
    if a.badpage:
        verify(run(a,a.out/"badpage",files,a.badpage.read_bytes(),witness,640,True),640,True)
    if a.trial:
        verify(run(a,a.out/"trial",files,a.trial.read_bytes(),witness,640,False,True),640,False,True)
if __name__=="__main__":main()
