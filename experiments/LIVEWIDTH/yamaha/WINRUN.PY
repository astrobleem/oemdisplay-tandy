"""Run isolated stock Win3.0 /R both cold Yamaha viewport shapes on 86Box."""
import argparse
import fcntl
from importlib.machinery import SourceFileLoader
import os
from pathlib import Path
import pty
import select
import shutil
import subprocess as sp
import time
import zipfile
HERE=Path(__file__).resolve().parent
native=SourceFileLoader("yb_native",str(HERE/"YAMRUN.PY")).load_module()
dos=native.dos

def build(a,out,source=None):
    out.mkdir()
    shutil.copyfile(HERE/"TEXTCHK.ASM",out/"TEXTCHK.ASM")
    shutil.copyfile(source or HERE/"YAMTEST.C",out/"YAMTEST.C")
    dos(out/"YAMTEST.DEF",'''NAME YAMTEST
EXETYPE WINDOWS
CODE PRELOAD MOVEABLE DISCARDABLE
DATA PRELOAD MOVEABLE MULTIPLE
HEAPSIZE 2048
STACKSIZE 4096
''')
    dos(out/"RUN.BAT",r'''@echo off
SET PATH=T:\BIN;Z:\
SET INCLUDE=T:\DDK\286\INC;T:\INCLUDE
SET LIB=T:\LIB;T:\DDK\286\LIB
CL /nologo /c /G0 /Gw /AS /W3 /Os YAMTEST.C > BUILD.LOG
IF ERRORLEVEL 1 GOTO END
LINK4 /NOE /NOD YAMTEST.OBJ,YAMTEST.EXE,,LIBW+SLIBCEW,YAMTEST.DEF >> BUILD.LOG
IF ERRORLEVEL 1 GOTO END
MASM /LA TEXTCHK.ASM,TEXTCHK.OBJ,TEXTCHK.LST; >> BUILD.LOG
IF ERRORLEVEL 1 GOTO END
LINK TEXTCHK.OBJ,TEXTCHK.EXE,TEXTCHK.MAP; >> BUILD.LOG
IF ERRORLEVEL 1 GOTO END
T:\DDK\TOOLS\EXE2BIN TEXTCHK.EXE TEXTCHK.COM >> BUILD.LOG
IF ERRORLEVEL 1 GOTO END
ECHO PASS >> BUILD.LOG
:END
EXIT
''')
    dos(out/"DOSBOX.CFG",f'''[sdl]
output=surface
[dosbox]
machine=cga
memsize=0
memsizekb=640
working directory option=force
working directory default={out}
[cpu]
core=normal
cputype=8086_prefetch
cycles=fixed 200000
[mixer]
nosound=true
[autoexec]
@echo off
mount C "{out}"
mount T "{a.tools}" -ro
C:
RUN.BAT
EXIT
''')
    with (out/"HOST.LOG").open("wb") as f, a.lease.open("rb") as lock:
        fcntl.flock(lock,fcntl.LOCK_EX)
        sp.run([a.dosbox,"-nopromptfolder","-conf",out/"DOSBOX.CFG"],cwd=out,
               env=dict(os.environ,HOME=str(out),SDL_VIDEODRIVER="dummy",SDL_AUDIODRIVER="dummy"),
               stdout=f,stderr=sp.STDOUT,check=True,timeout=80)
    log=(out/"BUILD.LOG").read_text()
    assert log.strip().endswith("PASS") and "0 Severe" in log,log
    p=out/"YAMTEST.EXE";b=bytearray(p.read_bytes());i=int.from_bytes(b[60:64],"little")
    assert b[i:i+2]==b"NE"
    b[i+62:i+64]=b"\0\3";p.write_bytes(b)
    return p,out/"TEXTCHK.COM"

def setini(src,name,value):
    lines=src.splitlines();key=name.lower()+"="
    stop=next((i for i,l in enumerate(lines[1:],1) if l.startswith("[")),len(lines))
    eligible=[i for i,l in enumerate(lines[:stop]) if l.lower().startswith(key)]
    assert len(eligible)==1,(key,eligible)
    lines[eligible[0]]=name+"="+value
    return "\n".join(lines)+"\n"

def run(a,out,exe,check,files,fixed,verify_run=None,extra=(),txn=False):
    out.mkdir()
    disk=out/"disk.img";shutil.copyfile(a.seed,disk)
    def mt(n,*s,check=True):
        return sp.run([a.mtools/n,"-i",str(disk)+"@@8704",*map(str,s)],stdout=sp.PIPE,
                      stderr=sp.DEVNULL,check=check,cwd=out).stdout
    def put(name,data):
        p=out/name.split("/")[-1]
        if isinstance(data,bytes):p.write_bytes(data)
        else:dos(p,data)
        mt("mcopy","-o",p,"::/"+name)
    for directory in ("WINDOWS","WINDOWS/SYSTEM","WINDOWS/TEMP"):mt("mmd","::/"+directory)
    get=lambda f:(a.windows/f).read_bytes()
    for name in ("WIN.COM","NOTEPAD.EXE"):put("WINDOWS/"+name,get(name))
    for name in ("COMM.DRV","GDI.EXE","KERNEL.EXE","KEYBOARD.DRV","LZEXPAND.DLL",
              "NOMOUSE.DRV","SOUND.DRV","SYSTEM.DRV","USER.EXE","WIN87EM.DLL","WINOLDAP.MOD",
              "COURA.FON","HELVA.FON","TMSRA.FON"):
        put("WINDOWS/SYSTEM/"+name,get("SYSTEM/"+name))
    for name in ("CGA.GR2","XTCSYS.FON","XTCFIX.FON","XTCOEM.FON"):
        put("WINDOWS/SYSTEM/"+name,files[name])
    for path in (a.driver,exe,check):
        put(("WINDOWS/SYSTEM/" if path==a.driver else "")+path.name,path.read_bytes())
    s=get("SYSTEM.INI").decode("latin1")
    for k,v in (("display.drv",a.driver.name),("shell",r"C:\YAMTEST.EXE"),("286grabber","CGA.GR2"),
                ("mouse.drv","NOMOUSE.DRV"),("fixedfon.fon","XTCFIX.FON"),("oemfonts.fon","XTCOEM.FON"),("fonts.fon","XTCSYS.FON")):
        s=setini(s,k,v)
    put("WINDOWS/SYSTEM.INI",s)
    s=get("WIN.INI").decode("latin1")
    for k,v in (("load",""),("run","")):s=setini(s,k,v)
    s+=f"\n[Yamaha B800 viewport]\nEmulatorFixture=1\nFixed={int(fixed)}\nOwnedTransaction={int(txn)}\n"
    put("WINDOWS/WIN.INI",s)
    put("YAMTEST.INI",f"[Fixture]\nWidth={160 if fixed else 320}\n")
    put("CONFIG.SYS","FILES=40\nBUFFERS=20\nSHELL=C:\\COMMAND.COM C:\\ /E:1024 /P\n")
    put("AUTOEXEC.BAT",r'''@ECHO OFF
PATH=C:\WINDOWS;C:\WINDOWS\SYSTEM;C:\
SET TEMP=C:\WINDOWS\TEMP
CD \WINDOWS
WIN /R > C:\WINLOG.TXT
CD \
C:\TEXTCHK.COM
IF ERRORLEVEL 1 GOTO BAD
ECHO MODE3 > TEXT.OK
ECHO EXITED > DOS.OK
GOTO END
:BAD
ECHO TEXT_FAIL > FAIL.OK
:END
''')
    shutil.copyfile(HERE/"YAMAHA.CFG",out/"machine.cfg")
    home=out/"home";home.mkdir(mode=0o700)
    env=dict(os.environ,HOME=str(home),XDG_CONFIG_HOME=str(home),XDG_CACHE_HOME=str(home),
             XDG_DATA_HOME=str(home),XDG_RUNTIME_DIR=str(home),ROM_PATH=str(a.roms),
             SDL_VIDEODRIVER="dummy",SDL_RENDER_DRIVER="software",SDL_AUDIODRIVER="dummy",ALSOFT_DRIVERS="null")
    with a.lease.open("rb") as lock, (out/"BOX.LOG").open("wb") as f:
        fcntl.flock(lock,fcntl.LOCK_EX)
        master,slave=pty.openpty()
        p=sp.Popen([a.emu,"-N","-P",out,"-L",out/"VM.LOG",out/"machine.cfg"],cwd=out,
                    env=env,stdin=slave,stdout=slave,stderr=f,start_new_session=True)
        os.close(slave)
        start=time.monotonic();sent=False;done=b"";failed=b""
        try:
            while p.poll() is None and time.monotonic()-start<100:
                if select.select([master],[],[],.2)[0]:
                    try:f.write(os.read(master,4096));f.flush()
                    except OSError:break
                if not sent and time.monotonic()-start>1:
                    os.write(master,b"fastfwd\n");sent=True
                done=mt("mtype","::/DOS.OK",check=False)
                failed=mt("mtype","::/FAIL.OK",check=False)
                if done or failed:break
        finally:
            if p.poll() is None:
                try:os.write(master,b"exit\n");p.wait(timeout=6)
                except (OSError,sp.TimeoutExpired):
                    p.terminate()
                    try:p.wait(timeout=4)
                    except sp.TimeoutExpired:p.kill();p.wait()
            os.close(master)
    for n in ("YAMTEST.LOG","CUR0.BIN","CUR1.BIN","CUR2.BIN","DOS.OK","TEXT.OK","WINLOG.TXT","FAIL.OK")+tuple(extra):
        (out/n).write_bytes(mt("mtype","::/"+n,check=False))
    assert done.startswith(b"EXITED") and not failed and p.returncode==0,(done,failed,p.returncode)
    assert (out/"TEXT.OK").read_bytes().startswith(b"MODE3")
    (verify_run or verify)(out,fixed)

def verify(out,fixed):
    log=(out/"YAMTEST.LOG").read_text().splitlines()
    rows=[f"WIDTH={160 if fixed else 320}",f"HEIGHT={200 if fixed else 400}"]+[s+"=1" for s in (
        "ARMED_NATIVE_B800 HELD_AND_DESKTOP CUSTOM_CLIP RESTORE_CLIP HOME NATIVE_HOME_INK".split())]
    rows+=[s+"=1" for s in ("OFFSCREEN_CLIPPED FIXED_PAN_REFUSED" if fixed else "FAR_LOGICAL_INK FAR_STROKE XY_CROP").split()]
    rows+=[s+"=1" for s in "CURSOR_ON_CORRECT_VIEW FRESH_AND_HELD HOME_RESTORED ORIGINAL_HELD PASS".split()]
    assert log==rows,log
    before=(out/"CUR0.BIN").read_bytes();during=(out/"CUR1.BIN").read_bytes();after=(out/"CUR2.BIN").read_bytes()
    assert len(before)==len(during)==len(after)==16384 and before==after
    diff=[(2*(i%8192%80),2*(i%8192//80)+(i//8192)) for i,(a,b) in enumerate(zip(before,during)) if a!=b]
    assert len(diff)>=8 and all(14<=x<54 and 14<=y<55 for x,y in diff),diff
    print(f"Yamaha {'fixed' if fixed else 'full'}: {len(rows)} exact rows, {len(diff)} packed cursor bytes changed only in expected footprint, saved bytes restored, BIOS/DOS text returned.")

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for n in ("tools","dosbox","lease","out","emu","roms","seed","mtools","windows","packet","driver"):
        p.add_argument("--"+n,type=lambda s:Path(s).resolve(),required=True)
    p.add_argument("--only",choices=("fixed","full"))
    a=p.parse_args();a.out.mkdir()
    exe,check=build(a,a.out/"build")
    with zipfile.ZipFile(a.packet) as z:
        files={n:z.read(n) for n in ("CGA.GR2","XTCSYS.FON","XTCFIX.FON","XTCOEM.FON")}
    for name in ("fixed","full"):
        if not a.only or a.only==name:run(a,a.out/name,exe,check,files,name=="fixed")
if __name__=="__main__":main()
