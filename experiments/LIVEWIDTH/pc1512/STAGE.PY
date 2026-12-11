#!/usr/bin/env python3
"""Build-source staging for the opt-in Amstrad PC1512 Win3.0 real-mode preview."""
import argparse
import importlib.machinery
from pathlib import Path
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
SHELL_NAMES = {
    "TSHELL.C", "TSHELL.DEF", "TSHELL.RSP", "BUILD.BAT",
    "VFAT.C", "VFAT.H", "RAWREAD.C", "RAWREAD.H", "TSNAMES.C", "TSNAMES.H",
    "TSMENU.C", "TSMENU.H", "TSBAR.C", "TSBAR.H", "TSCP.C", "TSCP.H",
    "TSHOLD.C", "TSHOLD.H", "TSBOOT.C", "TSBOOT.H", "PSGOWN.H",
    "TNOTICE.C", "TNOTICE.H", "TSDLG.H", "PROGMENU.C", "PROGMENU.H",
    "GRPREAD.C", "GRPREAD.H", "TSAUX.C", "TSAUX.H", "TSSAVER.C", "TSSAVER.H",
    "TSSAVCFG.C", "TSSAVCFG.H", "TSSVOPT.C", "TSSVOPT.H",
    "SCFGCORE.C", "SCFGCORE.H", "SVCORE.C", "SVCORE.H",
    "TSDATE.C", "TSDATE.H", "DTCORE.C", "DTCORE.H",
}

def load(name):
    return importlib.machinery.SourceFileLoader(name, str(HERE / (name + ".PY"))).load_module()

def doscopy(source, target):
    data = source.read_bytes().replace(b"\r\n", b"\n")
    target.write_bytes(data.replace(b"\n", b"\r\n"))

def stage(high, low, colors, out, root=ROOT):
    """Clone staged BUILD88 inputs and leave the installed/standard driver alone."""
    if len({high, low, colors}) != 3 or any(not (p / "EGA" / "TSOFT.ASM").is_file()
                                          for p in (high, low, colors)):
        raise ValueError("Choose distinct staged 640x200x4, 320x200x4 and 320x200x16 renderer trees.")
    if any(out == p or p in out.parents for p in (high, low, colors)):
        raise ValueError("Destination must be outside all three input trees.")
    adapter = root / "src" / "pc1512" / "P15PATCH.PY"
    if not adapter.is_file():
        raise ValueError("Cannot find the repository PC1512 source.")
    out.mkdir(parents=True, exist_ok=False)
    renderer = out / "renderer"
    shutil.copytree(high, renderer, ignore=shutil.ignore_patterns(
        "*.OBJ", "*.DRV", "*.MAP", "*.LST", "*.LOG", "*.RES", "*.EXE",
        "*.obj", "*.log", "*.lst", "*.exe", "*.drv", "__pycache__", "BUILD.CNF"))
    load("DEPTHWIN").stage(renderer, low, colors, adapter, 640)
    load("PANPORT").stage(renderer)
    shell = out / "shell"
    shell.mkdir()
    seed = root / "examples" / "TSHELL"
    for name in sorted(SHELL_NAMES):
        # Normalise LF for the exact contextual patch before restoring DOS CRLF.
        (shell / name).write_bytes((seed / name).read_bytes().replace(b"\r\n", b"\n"))
    for rel in ("libtandywin/LTWUI.C", "libtandywin/LTWUI.H",
                "src/panui/PANOWN.C", "src/panui/PANOWN.H"):
        doscopy(root / rel, shell / Path(rel).name)
    with (HERE / "SHELL.PAT").open("rb") as diff:
        subprocess.run(["patch", "--batch", "--forward", "--fuzz=0", "-p1"],
                       cwd=shell, stdin=diff, check=True)
    load("ADAPSHELL").stage_disposable_tree(shell)
    load("PANMENU").stage(shell)
    for name in sorted(SHELL_NAMES):
        doscopy(shell / name, shell / name)
    panel = out / "panel"
    panel.mkdir()
    for name in ("WINVIEW.C", "WINVIEW.DEF", "WINVIEW.RSP", "BUILD.BAT"):
        doscopy(HERE / "panel" / name, panel / name)
    for name in ("P15TEXT.ASM", "P15BOOT.BAT"):
        doscopy(HERE / name, out / name)
    return renderer, shell, panel

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for option in ("high", "low", "colors", "out"):
        parser.add_argument("--" + option, type=Path, required=True)
    a = parser.parse_args()
    stage(a.high.resolve(), a.low.resolve(), a.colors.resolve(), a.out.resolve())

if __name__ == "__main__":
    sys.dont_write_bytecode = True
    main()
