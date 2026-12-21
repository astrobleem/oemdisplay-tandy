#!/usr/bin/env python3
"""Opt-in fixed 320x200x16 converter preview; never stages an installer."""
import argparse
from contextlib import contextmanager
import os
import importlib.machinery
from pathlib import Path
import re

HERE = Path(__file__).resolve().parent
MODE = "320x200x16"
LOOP = re.compile(
    r"    mov ah,\[si\]\n    mov bl,\[si\+(\d+)\]\n"
    r"    mov bh,\[si\+(\d+)\]\n    mov dh,\[si\+(\d+)\]\n"
    r"    rept 4\n(?:(?!    endm\n).)*?\n      stosb\n    endm\n", re.S)


def spread(n):
    """Pack four bits into four 1-bit Tandy nibbles, left pixel first."""
    return ((n & 8) << 1) | ((n & 4) >> 2) | ((n & 2) << 11) | ((n & 1) << 8)


def converter():
    out = [
        "; Four plane bytes -> eight packed pixels, one 32-byte LUT.",
        "; DS:SI source and ES:DI output match the replaced inline loops.",
        "; Clobbers AX/BX and flags; leaves CX intact and advances DI by four.",
        "TFastGroup proc near",
        "    push cx",
        "    mov cl,4",
    ]
    for high in (True, False):
        for i, off in enumerate((120, 0, 40, 80)):
            addr = f"[si+{off}]" if off else "[si]"
            if i:
                out.append("    shl ax,1")
            out += [f"    mov bl,{addr}", "    xor bh,bh"]
            out.append("    shr bl,cl" if high else "    and bl,0Fh")
            out += ["    shl bx,1", f"    {'or' if i else 'mov'} ax,cs:TFastSpread[bx]"]
        out.append("    stosw")
    out += ["    pop cx", "    ret", "TFastGroup endp", "TFastSpread label word"]
    for n in range(0, 16, 4):
        out.append("    dw " + ",".join(f"0{spread(i):04X}h" for i in range(n, n + 4)))
    return "\n".join(out) + "\n\n"


def transform(raw):
    t = raw.decode("latin1").replace("\r\n", "\n")
    anchor = "public FlushShadow,FlushRows\n"
    matches = list(LOOP.finditer(t))
    if (t.count(anchor) != 1 or t.count("TFastGroup") or "xyc_group:" in t
            or len(matches) != 4 or any(m.groups() != ("40", "80", "120") for m in matches)):
        raise ValueError("PERF320 requires the exact fixed 320x200x16 flush layout")
    result = LOOP.sub("    call TFastGroup\n", t)
    return result.replace(anchor, converter() + anchor).replace("\n", "\r\n").encode("latin1")


@contextmanager
def emulator_slot(path):
    """Use the caller's existing shared emulator lease, never a private substitute."""
    with path.open("rb") as lease:
        if os.name == "nt":
            import msvcrt
            msvcrt.locking(lease.fileno(), msvcrt.LK_NBLCK, 1)
        else:
            import fcntl
            fcntl.lockf(lease, fcntl.LOCK_EX | fcntl.LOCK_NB, 1)
        try:
            yield
        finally:
            if os.name == "nt":
                lease.seek(0)
                msvcrt.locking(lease.fileno(), msvcrt.LK_UNLCK, 1)
            else:
                fcntl.lockf(lease, fcntl.LOCK_UN, 1)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--repo", type=Path, required=True)
    p.add_argument("--dosbox", type=Path, required=True)
    p.add_argument("--lease", type=Path, required=True)
    p.add_argument("--out", type=Path, required=True)
    p.add_argument("--mode", choices=[MODE], default=MODE)
    args = p.parse_args()

    # Apply after the already-qualified Output/text changes, and only to
    # the freshly staged renderer. No release or HPXY producer imports this.
    import sys
    calc = importlib.machinery.SourceFileLoader("perf320_calc", str(HERE / "BUILDCALC.PY")).load_module()
    load = calc.load
    def hook(name):
        mod = load(name)
        if name == "CALCLIVE":
            port = mod.port
            def staged(renderer, mode, repo):
                port(renderer, mode, repo)
                path = Path(renderer) / "EGA/TSOFT.ASM"
                path.write_bytes(transform(path.read_bytes()))
            mod.port = staged
        return mod
    saved_argv = sys.argv
    calc.load = hook
    sys.argv = [saved_argv[0], "--repo", str(args.repo), "--dosbox", str(args.dosbox),
                "--out", str(args.out), "--mode", MODE]
    try:
        with emulator_slot(args.lease):
            calc.main()
    finally:
        calc.load = load
        sys.argv = saved_argv


if __name__ == "__main__":
    main()
