"""Build/run the bounded DOSBox-X 8086 PCjr prerequisite witness."""
import argparse, fcntl, os, pathlib, shutil, subprocess, zipfile
HERE=pathlib.Path(__file__).resolve().parent
def put(p,s):
    p.write_bytes(s.replace("\r\n","\n").replace("\n","\r\n").encode("latin1"))
def setini(path,key,value):
    src=path.read_text(encoding="latin1")
    key=key+"="
    lines=src.splitlines()
    stop=next((i for i,line in enumerate(lines[1:],1) if line.startswith("[")),len(lines))
    hits=[i for i,l in enumerate(lines[:stop]) if l.startswith(key)]
    if len(hits)!=1: raise ValueError((path,key,hits))
    lines[hits[0]]=key+value
    put(path,"\n".join(lines)+"\n")
def cfg(out,machine,cwd,batch="RUN.BAT",mount=None):
    put(out/"RUN.CNF", f'''[sdl]
output=surface
[dosbox]
machine={machine}
memsize=0
memsizekb=640
working directory option=force
working directory default={out}
[cpu]
core=normal
cputype=8086_prefetch
cycles=fixed 200000
fpu=false
[dos]
xms=false
ems=false
umb=false
[mixer]
nosound=true
[autoexec]
@echo off
mount C "{cwd}"
'''+(f'mount T "{mount}" -ro\n' if mount else "")+f"C:\n{batch}\nEXIT\n")
    return out/"RUN.CNF"
def guest(exe,config,timeout):
    log=config.with_suffix(".LOG")
    with log.open("wb") as f:
        subprocess.run([exe,"-nopromptfolder","-conf",config], env=dict(
            os.environ,SDL_VIDEODRIVER="dummy",SDL_AUDIODRIVER="dummy",
            HOME=str(config.parent)), cwd=config.parent, stdout=f,stderr=subprocess.STDOUT,
            check=True,timeout=timeout)
def main():
    p=argparse.ArgumentParser(description=__doc__)
    for n in ("tools","dosbox","lease","out","driver","windows","packet"):
        p.add_argument("--"+n,type=pathlib.Path,required=True)
    p.add_argument("--fault-fixture",action="store_true",help="Expect the isolated late readiness refusal")
    a=p.parse_args()
    out=a.out.resolve()
    out.mkdir()
    build=out/"build";build.mkdir()
    shutil.copyfile(HERE/"JRWIT.C",build/"JRWIT.C")
    put(build/"JRWIT.DEF",'''NAME JRWIT
EXETYPE WINDOWS
CODE PRELOAD MOVEABLE DISCARDABLE
DATA PRELOAD MOVEABLE MULTIPLE
HEAPSIZE 4096
STACKSIZE 4096
''')
    put(build/"RUN.BAT",r'''@echo off
set path=T:\BIN;Z:\
set include=T:\DDK\286\INC;T:\INCLUDE
set lib=T:\LIB;T:\DDK\286\LIB
CL /nologo /c /G0 /Gw /AS /W3 /Os JRWIT.C > BUILD.LOG
IF ERRORLEVEL 1 GOTO DONE
LINK4 /NOE /NOD JRWIT.OBJ,JRWIT.EXE,,LIBW+SLIBCEW,JRWIT.DEF >> BUILD.LOG
IF ERRORLEVEL 1 GOTO DONE
ECHO PASS >> BUILD.LOG
:DONE
EXIT
''')
    exe=a.dosbox.resolve()
    with a.lease.resolve().open("rb") as lock:
        fcntl.flock(lock,fcntl.LOCK_EX)
        guest(exe,cfg(build,"cga",build,mount=a.tools.resolve()),60)
    witness=bytearray((build/"JRWIT.EXE").read_bytes())
    ne=int.from_bytes(witness[60:64],"little")
    assert witness[ne:ne+2]==b"NE" and "PASS" in (build/"BUILD.LOG").read_text()
    witness[ne+62:ne+64]=b"\0\3"
    with zipfile.ZipFile(a.packet) as z:
        files={name.split("/")[-1]:z.read(name) for name in z.namelist() if name.startswith("JRPAN/")}
    for machine in ("pcjr","tandy"):
        dest=out/machine;dest.mkdir()
        c=dest/"CROOT";c.mkdir()
        (c/"JRGUARD.COM").write_bytes(files["JRGUARD.COM"])
        if machine=="pcjr":
            w=c/"WINDOWS";shutil.copytree(a.windows,w)
            (w/"TEMP").mkdir(exist_ok=True)
            for name in ("JRGRAB.GR2","XTESYS.FON","XTEOEM.FON","XTEFIX.FON"):
                (w/"SYSTEM"/name).write_bytes(files[name])
            (w/"SYSTEM/JRPAN.DRV").write_bytes(a.driver.read_bytes())
            (w/"JRWIT.EXE").write_bytes(witness)
            if a.fault_fixture: put(c/"JRFAULT.INI","[fixture]\nlate=1\n")
            for key,val in [("shell","JRWIT.EXE"),("display.drv","JRPAN.DRV"),("286grabber","JRGRAB.GR2"),("mouse.drv","NOMOUSE.DRV")]:
                setini(w/"SYSTEM.INI",key,val)
            for key,val in [("fonts.fon","XTESYS.FON"),("fixedfon.fon","XTEFIX.FON"),("oemfonts.fon","XTEOEM.FON")]:
                setini(w/"SYSTEM.INI",key,val)
            for key in ("load","run"):setini(w/"WIN.INI",key,"")
        put(c/"RUN.BAT",r'''@ECHO OFF
C:\JRGUARD.COM > C:\GUARD.TXT
IF ERRORLEVEL 1 GOTO DENY
ECHO GUARD_OK > C:\GUARD.OK
SET PATH=C:\WINDOWS;C:\WINDOWS\SYSTEM;Z:\
SET TEMP=C:\WINDOWS\TEMP
CD \WINDOWS
WIN /R > C:\WINLOG.TXT
ECHO DOS_RETURN > C:\RETURN.OK
GOTO END
:DENY
ECHO GUARD_REFUSED > C:\DENY.OK
:END
EXIT
''')
        with a.lease.resolve().open("rb") as lock:
            fcntl.flock(lock,fcntl.LOCK_EX)
            guest(exe,cfg(dest,machine,c),90)
        if machine=="tandy":
            assert "not an IBM PCjr" in (c/"GUARD.TXT").read_text() and (c/"DENY.OK").exists() and not (c/"GUARD.OK").exists()
            print("Wrong hardware refused by unchanged DOS launcher")
        else:
            assert (c/"GUARD.OK").exists() and (c/"RETURN.OK").exists()
            lines=(c/"JRWIT.LOG").read_text().splitlines()
            expected=("MATCHED_DRIVER","BIOS_CONVENTIONAL_640","ACTIVE_RESERVED_PAGE","FULL_SPAN",
                      "HOME","PAINT_FAR_EDGE","FAR_EDGE","BANKED_PHYSICAL")
            expected+=(("ADMISSION_LOST","MOVE_REFUSED","UNCHANGED_CROP","UNCHANGED_SCANOUT")
                       if a.fault_fixture else ("RECHECK_AFTER_MOVE","HOME_AGAIN","PAINT_HOME"))
            expected+=("COMPLETE",)
            assert lines==[k+"=1" for k in expected],lines
            print(f"PCjr original Windows 3.0 /R {len(expected)}/{len(expected)}, DOS guard and DOS return")
if __name__=="__main__":main()
