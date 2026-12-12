"""Create the new, isolated Tandy heavy-breakpoint control run directory."""
import argparse
from pathlib import Path

p = argparse.ArgumentParser(description=__doc__)
p.add_argument("new_run_directory", type=Path)
root = p.parse_args().new_run_directory.resolve()
if not root.is_relative_to(Path("/dev/shm")) or root == Path("/dev/shm"):
    p.error("the scratch control directory must be below /dev/shm")
if any(c in str(root) for c in ('"', '\r', '\n')):
    p.error("invalid path")
(root / "C").mkdir(parents=True, exist_ok=False)
code = (bytes.fromhex("0e1f0e07fcbe0001bf2401b92400f3a6750b")
        + b"\x90" * 6 + bytes.fromhex("b8004ccd21b8014ccd21") + b"\x90" * 2)
assert len(code) == 36 and code[24:29] == bytes.fromhex("b8004ccd21")
negative = bytearray(code)
negative[24] = 0x90
(root / "C/CMPCODE.COM").write_bytes(code + code)
(root / "C/NEGCODE.COM").write_bytes(negative + code)
(root / "C/CHECK.BAT").write_bytes(
    b"@echo off\r\nNEGCODE.COM\r\nif not errorlevel 1 goto FAIL\r\n"
    b"echo NEGATIVE_CONTROL_OK>NEGATIVE.TXT\r\nDEBUGBOX CMPCODE.COM\r\n"
    b"if errorlevel 1 goto FAIL\r\necho SELF_COMPARE_36_OK>RESULT.TXT\r\ngoto END\r\n"
    b":FAIL\r\necho SELF_COMPARE_FAILED>RESULT.TXT\r\n:END\r\n")
(root / "run.conf").write_text(f"""[sdl]
output=surface
showmenu=false
fullscreen=false
[dosbox]
machine=tandy
memsize=0
memsizekb=640
debuggerrun=debugger
working directory option=force
working directory default={root}
[cpu]
core=normal
cputype=8086_prefetch
cycles=fixed 200000
fpu=false
[render]
aspect=false
scaler=normal2x
frameskip=0
[dos]
xms=false
ems=false
umb=false
[mixer]
nosound=true
[autoexec]
@echo off
mount C "{root}/C"
C:
CHECK.BAT
EXIT
""")
