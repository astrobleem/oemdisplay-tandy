"""Standalone emulator-only Yamaha 8088 modeset and crop verification."""
import argparse
import fcntl
import os
from pathlib import Path
import pty
import select
import shutil
import subprocess as sp
import time
from PIL import Image

HERE=Path(__file__).resolve().parent
PALETTE_REGS=bytes.fromhex("00 00 00 05 00 50 00 55 05 00 05 05 05 20 05 55 "
                          "02 22 02 27 02 72 02 77 07 22 07 27 07 72 07 77")
PALETTE=tuple(tuple(v*255//7 for v in (r&7,g>>4,g&7))
              for r,g in zip(PALETTE_REGS[::2],PALETTE_REGS[1::2]))
W,H=160,200

def dos(p,s):
    p.write_bytes(s.replace("\r\n","\n").replace("\n","\r\n").encode("latin1"))

def build(a,out):
    out.mkdir()
    shutil.copyfile(HERE/"YAMPAN.ASM",out/"YAMPAN.ASM")
    dos(out/"RUN.BAT",r'''@echo off
T:\BIN\MASM /LA YAMPAN.ASM,YAMPAN.OBJ,YAMPAN.LST; > BUILD.LOG
IF ERRORLEVEL 1 GOTO END
T:\BIN\LINK YAMPAN.OBJ,YAMPAN.EXE,YAMPAN.MAP; >> BUILD.LOG
IF ERRORLEVEL 1 GOTO END
T:\DDK\TOOLS\EXE2BIN YAMPAN.EXE YAMPAN.COM >> BUILD.LOG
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
[midi]
mididevice=none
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
    assert "0 Severe" in log and log.strip().endswith("PASS"),log
    return (out/"YAMPAN.COM").read_bytes()

def oracle(x,y):
    color=((y//13)*3+(x//8)*5+1)&15
    return color^15 if x&1 else color

def offsets():
    return [(y&1)*8192+(y//2)*80 for y in range(H)]

def verify_raw(raw,left,top):
    assert len(raw)==16384,len(raw)
    indices=[]
    for y,offset in enumerate(offsets()):
        for x in range(W):
            v=raw[offset+x//2]
            pixel=(v&15) if x&1 else v>>4
            assert pixel==oracle(x+left,y+top),(x,y,pixel,oracle(x+left,y+top))
            indices.append(pixel)
    assert set(indices)==set(range(16))
    return indices

def verify_screen(path,indices):
    screen=Image.open(path).convert("RGB")
    # The pinned Yamaha model repeats each packed logical pixel four
    # times horizontally. The emulator can optionally double scanlines.
    for dy in (1,2):
        margin_x=screen.width-W*4
        margin_y=screen.height-H*dy
        if not (0<=margin_x<=16 and 0<=margin_y<=16):continue
        reference=Image.new("RGB",(W,H))
        reference.putdata([PALETTE[i] for i in indices])
        reference=reference.resize((W*4,H*dy),Image.Resampling.NEAREST)
        expected=reference.tobytes()
        for y in range(margin_y+1):
            for x in range(margin_x+1):
                actual=screen.crop((x,y,x+W*4,y+H*dy))
                if actual.tobytes()==expected:return x,y,dy
    raise AssertionError(f"Screenshot is not the independently decoded Yamaha crop: {path.name} {screen.size}")

def native(a,out,blob):
    out.mkdir()
    img=out/"disk.img";shutil.copyfile(a.seed,img)
    def mt(command,*args,check=True):
        return sp.run([a.mtools/command,"-i",str(img)+"@@8704",*map(str,args)],cwd=out,
                      stdout=sp.PIPE,stderr=sp.DEVNULL,check=check).stdout
    (out/"YAMPAN.COM").write_bytes(blob)
    shutil.copyfile(HERE/"YAMAHA.CFG",out/"machine.cfg")
    dos(out/"CONFIG.SYS","FILES=30\nBUFFERS=12\n")
    dos(out/"AUTOEXEC.BAT",r'''@echo off
YAMPAN > NUL
IF NOT ERRORLEVEL 1 GOTO BAD
ECHO REFUSED > NOOPT.OK
YAMPAN /LAB
IF ERRORLEVEL 1 GOTO BAD
ECHO EXITED > DOS.OK
GOTO END
:BAD
ECHO FAILURE > FAIL.OK
:END
''')
    for name in ("YAMPAN.COM","CONFIG.SYS","AUTOEXEC.BAT"):mt("mcopy","-o",out/name,"::/")
    home=out/"home";home.mkdir(mode=0o700)
    env=dict(os.environ,HOME=str(home),XDG_CONFIG_HOME=str(home),
             XDG_CACHE_HOME=str(home),XDG_DATA_HOME=str(home),XDG_RUNTIME_DIR=str(home),
             ROM_PATH=str(a.roms),SDL_VIDEODRIVER="dummy",SDL_RENDER_DRIVER="software",
             SDL_AUDIODRIVER="dummy",ALSOFT_DRIVERS="null")
    with a.lease.open("rb") as lock, (out/"BOX.LOG").open("wb") as f:
        fcntl.flock(lock,fcntl.LOCK_EX)
        master,slave=pty.openpty()
        p=sp.Popen([a.emu,"-N","-P",out,"-L",out/"VM.LOG",out/"machine.cfg"],cwd=out,
                    env=env,stdin=slave,stdout=slave,stderr=f,start_new_session=True)
        os.close(slave)
        start=time.monotonic();sent=accelerate=False;failed=b"";done=b""
        try:
            while time.monotonic()-start<90 and p.poll() is None:
                if select.select([master],[],[],.12)[0]:
                    try:f.write(os.read(master,4096));f.flush()
                    except OSError:break
                if not accelerate and time.monotonic()-start>1:
                    os.write(master,b"fastfwd\n")
                    accelerate=True
                if not sent and mt("mtype","::/FAR.HLD",check=False).startswith(b"FAR"):
                    # Time is bounded in-guest and no live FAT writes are made.
                    os.write(master,b"screenshot\n")
                    sent=True
                failed=mt("mtype","::/FAIL.OK",check=False)
                done=mt("mtype","::/DOS.OK",check=False)
                if failed or done:break
        finally:
            if p.poll() is None:
                try:os.write(master,b"exit\n");p.wait(timeout=6)
                except (OSError,sp.TimeoutExpired):
                    p.terminate()
                    try:p.wait(timeout=4)
                    except sp.TimeoutExpired:p.kill();p.wait()
            os.close(master)
    assert done.startswith(b"EXITED") and not failed and p.returncode==0,(done,failed,p.returncode)
    for n in ("HOME.BIN","FAR.BIN","BACK.BIN","TEXT.OK","DOS.OK","NOOPT.OK"):
        (out/n).write_bytes(mt("mtype","::/"+n))
    assert (out/"TEXT.OK").read_bytes().startswith(b"RESTORED")
    assert (out/"NOOPT.OK").read_bytes().startswith(b"REFUSED")
    home=(out/"HOME.BIN").read_bytes();far=(out/"FAR.BIN").read_bytes()
    assert home==(out/"BACK.BIN").read_bytes() and home!=far
    for tail in (slice(8000,8192),slice(16192,16384)):
        assert home[tail]==far[tail]
    verify_raw(home,0,0)
    indices=verify_raw(far,160,200)
    assert sent
    screens=sorted((out/"screenshots").glob("*.png"))
    assert len(screens)==1,screens
    x,y,sy=verify_screen(screens[0],indices)
    print(f"Yamaha B800: 64,000 decoded crop pixels, 16 RGB333 colors; "
          f"genuine far scanout matched at (offset {x},{y}; 4x{sy} replication); "
          "home restored, both blank tails untouched, DOS text returned.")

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for n in ("tools","dosbox","lease","out","emu","roms","seed","mtools"):
        p.add_argument("--"+n,type=lambda s:Path(s).resolve(),required=True)
    a=p.parse_args();a.out.mkdir()
    native(a,a.out/"vm",build(a,a.out/"build"))
if __name__=="__main__":main()
