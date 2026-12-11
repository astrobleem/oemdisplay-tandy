#!/usr/bin/env python3
"""Build the Tandy live-width preview with an owner-supplied Windows 3.0 DDK."""
import argparse
import importlib.machinery
import os
from pathlib import Path
import re
import shutil
import subprocess
import tarfile
import io

HERE=Path(__file__).resolve().parent
REPO=HERE.parents[1]
# Original, pre-RLE Tandy software renderer used by this real-mode experiment.
BASELINE="b73c77c"

def module(path):
    return importlib.machinery.SourceFileLoader("live_"+path.stem, str(path)).load_module()

def dos_bytes(s):
    return s.replace("\r\n","\n").replace("\n","\r\n").encode("latin1")

def copy_dos(src, dst):
    dst.write_bytes(dos_bytes(src.read_bytes().decode("latin1")))

def set_win30(path):
    data=bytearray(path.read_bytes())
    ne=int.from_bytes(data[60:64],"little")
    if data[:2]!=b"MZ" or data[ne:ne+2]!=b"NE":
        raise ValueError(f"Not an NE executable: {path.name}")
    data[ne+62:ne+64]=b"\x00\x03"
    path.write_bytes(data)

def emulator(dosbox, config, log):
    with log.open("wb") as out:
        subprocess.run([str(dosbox),"-conf",str(config)], stdout=out,
                       stderr=subprocess.STDOUT, timeout=120, check=True)

def checked(path):
    text=path.read_text(errors="replace")
    if (re.search(r"(?:error [ACL]\d+|fatal error)",text,re.I) or
            any(int(n) for n in re.findall(r"(\d+)\s+Severe\s+Errors",text))):
        raise RuntimeError(f"Build failed: {path}")

def build(tools,dosbox,out,tandy_cursor=False,pcjr=False):
    for p in (tools, out):
        if any(c in str(p) for c in ('"', '\r', '\n')):
            raise ValueError(f"Unsafe DOS mount path: {p}")
    out.mkdir()
    legacy=out/"legacy"
    legacy.mkdir()
    packed=subprocess.check_output(["git","-C",str(REPO),"archive",BASELINE,"src/tandysw"])
    with tarfile.open(fileobj=io.BytesIO(packed)) as archive:
        for member in archive.getmembers():
            parts=Path(member.name).parts
            if member.isfile() and parts[:2]==("src","tandysw") and ".." not in parts:
                destination=legacy.joinpath(*parts)
                destination.parent.mkdir(parents=True,exist_ok=True)
                destination.write_bytes(archive.extractfile(member).read())
    for name in ("BIN","DDK","LIB"):
        (legacy/name).symlink_to(tools/name,target_is_directory=True)
    baseline=legacy/"src/tandysw"
    renderer,resources=module(baseline/"build.py").prepare(legacy,out)
    module(baseline/"PORT8086.PY").port(renderer,legacy)
    module(baseline/"PORTDIB.PY").port(renderer,legacy)
    core=renderer/"BLDCOR.BAT"
    core.write_bytes(dos_bytes(core.read_text().replace("SET INCLUDE=",r"SET INCLUDE=R:\INC;")))
    for name in ("TSOFT.ASM","TCURSOR.ASM","TSOFT.DEF","TSOFT.LNK"):
        copy_dos(HERE/"driver"/name,renderer/"EGA"/name)
    copy_dos(HERE/"driver/MODELIVE.BAT",renderer/"MODELIVE.BAT")
    panel=out/"panel"
    panel.mkdir()
    for name in ("WINVIEW.C","WINVIEW.DEF","WINVIEW.RSP","BUILD.BAT"):
        copy_dos(HERE/"panel"/name,panel/name)
    if pcjr:
        copy_dos(HERE/"pcjr/WINVIEW.C",panel/"WINVIEW.C")
        module(HERE/"pcjr/PORT.PY").stage(renderer,panel)
    header=("[sdl]\nfullscreen=false\noutput=surface\n[dosbox]\nmachine=tandy\nmemsize=16\n"
            "[cpu]\ncore=normal\ncputype=386\ncycles=max\n[mixer]\nnosound=true\n[midi]\nmididevice=none\n"
            f'[autoexec]\nmount C "{tools}"\nmount R "{renderer}"\n'
            f'mount D "{resources}"\nmount P "{panel}"\n')
    for name, steps in (("core","R:\nBLDCOR"),("live","R:\nMODELIVE"),
                        ("resources","D:\nBUILD"),("panel","P:\nBUILD")):
        cfg=out/(name+".conf")
        cfg.write_text(header+steps+"\n",encoding="ascii")
        emulator(dosbox,cfg,out/(name+"-host.log"))
    for path in (renderer/"EGA/BUILD0.LOG",renderer/"EGA/MODE.LOG",
                 resources/"BUILD.LOG",panel/"BUILD.LOG"):
        checked(path)
    env=dict(os.environ,TANDY_REPO=str(legacy))
    subprocess.run(["python3",str(resources/"PACKRES.PY"),"build"],env=env,check=True)
    subprocess.run(["python3",str(resources/"PACKRES.PY"),"attach",str(resources/"TANDY.RES"),
                    str(renderer/"EGA/TSOFT.DRV"),str(out/"LIVE-RAW.DRV")],env=env,check=True)
    g=module(REPO/"tools/RESUI/GRAPHICS.PY")
    (out/"LIVE.DRV").write_bytes(g.driver((out/"LIVE-RAW.DRV").read_bytes(),320,preserve_cursor=tandy_cursor))
    shell=panel/"WINVIEW.EXE"
    set_win30(shell)
    shutil.copyfile(shell,out/"WINVIEW.EXE")
    shutil.copyfile(HERE/"panel/TWIDTH.BAT",out/"TWIDTH.BAT")
    (out/"TSUI7.FON").write_bytes(module(REPO/"tools/RESUI/TSUI7.PY").build())

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--tools",type=Path,required=True)
    p.add_argument("--dosbox",type=Path,required=True)
    p.add_argument("--out",type=Path,required=True)
    p.add_argument("--tandy-cursor",action="store_true",help="Preserve native cursor scaling instead of the TNDTST8 profile")
    p.add_argument("--pcjr",action="store_true",help="Build only the guarded PCjr experiment")
    a=p.parse_args()
    build(a.tools.resolve(),a.dosbox.resolve(),a.out.resolve(),a.tandy_cursor,a.pcjr)
