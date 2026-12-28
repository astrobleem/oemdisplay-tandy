#!/usr/bin/env python3
"""Rebuild the shipped Windows XT EX/HX packet from this repository (Linux only).

  python3 -B tools/REPRO/REPRO.PY --out FRESHDIR --deps DEPSDIR \
      --watcom WATCOM19DIR --compare PUBLISHED/WXTEXRC.ZIP

Steps, in order: verify the locked dependency bytes, make a commit-pinned
source view, build the five Tandy modes and HPXY under the emulator lease,
check the six drivers against their pins, then build the installer packet
with Open Watcom 1.9 and optionally compare it with a published ZIP.

This proves the binaries come from this committed source with the pinned
inputs. It does not prove runtime behaviour or hardware compatibility.

Exit codes: 0 everything requested matched; 1 a comparison differs;
2 bad arguments or a failed precondition; 3 emulator lease busy or another
emulator running; 4 a build step failed. Nothing is retried.
"""
import argparse
import hashlib
import json
import os
import re
import runpy
import shutil
import subprocess
import sys
import time
import zipfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PY = sys.executable
DEPS_LOCK = ROOT / "tools/BUILDDEPS/LOCK.JSON"
DEPS_PY = ROOT / "tools/BUILDDEPS/DEPS.PY"
EMULOCK = ROOT / "src/xtpan/EMULOCK.PY"
EXNEXT = ROOT / "tools/FONTPACK/EXNEXT.PY"
MODEPROF = ROOT / "src/tandysw/MODEPROF.PY"
BUILDRV = ROOT / "tools/HPDIB/BUILDRV.PY"
DIRTY_PATHS = ["src/tandysw", "src/hpxydib", "tools/HPDIB", "experiments/XYPAN",
               "experiments/XYRRECT", "experiments/XYSTRIP"]
MODES = ["320x200x16", "640x200x4", "160x200x16", "320x200x4", "640x200x2"]
HPXY = "HPXY.DRV"
PACKET = "WXTEXRC.ZIP"
BOUND_SECONDS = 420
SDL_ENV = {"SDL_VIDEODRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}


def die(code, msg):
    print("REPRO: " + msg, file=sys.stderr)
    sys.exit(code)


def fmt(n):
    return f"{n:,}"


def crc32(data):
    return zlib.crc32(data) & 0xFFFFFFFF


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def git(*args):
    return subprocess.run(["git", "-C", str(ROOT), *args], capture_output=True, text=True)


def last_line(path):
    try:
        lines = [x for x in path.read_text(errors="replace").splitlines() if x.strip()]
    except OSError:
        return ""
    return lines[-1][:160] if lines else ""


def tail(path, n=12):
    try:
        lines = path.read_text(errors="replace").splitlines()
    except OSError:
        return ""
    return "\n".join("    " + x for x in lines[-n:])


def run(cmd, log, env=None, cwd=None, timeout=None):
    log.parent.mkdir(parents=True, exist_ok=True)
    with log.open("w") as fh:
        try:
            return subprocess.run(cmd, cwd=cwd, env=env, stdout=fh,
                                  stderr=subprocess.STDOUT, timeout=timeout).returncode
        except subprocess.TimeoutExpired:
            return -1


def step(ctx, name, cmd, env=None, cwd=None, timeout=900, check=True):
    log = ctx["logs"] / (name + ".log")
    t0 = time.monotonic()
    rc = run(cmd, log, env=env, cwd=cwd, timeout=timeout)
    print(f"    {name}: exit {rc}, {round(time.monotonic() - t0, 1)} s | {last_line(log)}", flush=True)
    if check and rc != 0:
        die(4, f"{name} failed (exit {rc}). Log: {log}\n" + tail(log))
    return rc


def emulate(ctx, purpose, inner):
    """Run one emulator job under EMULOCK: lease, conflict check, watchdog, status record."""
    status = ctx["out"] / "status" / (purpose + ".json")
    status.parent.mkdir(parents=True, exist_ok=True)
    cmd = [PY, "-B", str(EMULOCK), "--lock", str(ctx["lock"]), "--seconds", str(BOUND_SECONDS),
           "--status", str(status), "--purpose", purpose, "--"] + inner
    rc = step(ctx, purpose, cmd, env=dict(os.environ, **SDL_ENV),
              timeout=BOUND_SECONDS + 300, check=False)
    rec = json.loads(status.read_text()) if status.exists() else {}
    if rc == 3:
        die(3, f"{purpose} was not run: {rec.get('refused', 'lease busy')}. "
               "The emulator lease is held or another emulator is running. Nothing was retried; "
               "rerun when it is free.")
    if rc != 0:
        die(4, f"{purpose} failed under the watchdog (exit {rec.get('exit_code')}, "
               f"bound reached: {bool(rec.get('terminated_at_bound'))}). Status: {status}\n"
               + tail(ctx["logs"] / (purpose + ".log")))


def watcom_env(w):
    env = dict(os.environ)
    env["WATCOM"] = str(w)
    env["PATH"] = str(w / "binl") + os.pathsep + env.get("PATH", "")
    env["INCLUDE"] = str(w / "h")
    return env


def watcom_version(w, env):
    p = subprocess.run([str(w / "binl" / "wcl")], env=env, capture_output=True, text=True)
    m = re.search(r"Version (\d+\.\d+)", p.stdout + p.stderr)
    return m.group(1) if m else None


def compare(built, published, results):
    b, p = built.read_bytes(), published.read_bytes()
    whole = b == p
    if whole:
        print(f"IDENTICAL {PACKET} {fmt(len(b))} bytes (whole file, sha256 {sha256(b)[:16]})")
    else:
        print(f"DIFFERS {PACKET} (whole file): built {fmt(len(b))} bytes sha256 {sha256(b)[:16]}; "
              f"published {fmt(len(p))} bytes sha256 {sha256(p)[:16]}")
    results.append(("packet", PACKET, "IDENTICAL" if whole else "DIFFERS"))
    with zipfile.ZipFile(built) as bz, zipfile.ZipFile(published) as pz:
        bn = {n for n in bz.namelist() if not n.endswith("/")}
        pn = {n for n in pz.namelist() if not n.endswith("/")}
        for n in sorted(bn | pn):
            if n not in pn:
                verdict, detail = "MISSING", "only in built ZIP"
            elif n not in bn:
                verdict, detail = "MISSING", "only in published ZIP"
            else:
                db, dp = bz.read(n), pz.read(n)
                verdict = "IDENTICAL" if db == dp else "DIFFERS"
                detail = f"{fmt(len(db))} bytes" if db == dp else \
                    f"built {fmt(len(db))} bytes, published {fmt(len(dp))} bytes"
            print(f"{verdict} {n} {detail}")
            results.append(("member", n, verdict))
    return whole


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out", type=Path, required=True, help="fresh output directory (must not exist)")
    ap.add_argument("--dosbox", type=Path, help="DOSBox-X binary (default: dosbox-x on PATH)")
    ap.add_argument("--watcom", type=Path, help="Open Watcom 1.9 directory with binl/ and h/")
    ap.add_argument("--deps", type=Path, help="already materialized dependency directory")
    ap.add_argument("--fetch", action="store_true",
                    help="without --deps: download the locked commit from GitHub (network)")
    ap.add_argument("--lock", type=Path,
                    help="emulator lease file shared with other tasks (default: OUT/emu.lock)")
    ap.add_argument("--compare", type=Path, help="published WXTEXRC.ZIP to compare member by member")
    ap.add_argument("--drivers-only", action="store_true", help="stop after the six drivers")
    ap.add_argument("--allow-dirty", action="store_true",
                    help="build even with uncommitted changes under the driver source paths")
    a = ap.parse_args()

    if not sys.platform.startswith("linux"):
        die(2, "Linux only. This is not Linux, so nothing was run. Use Ubuntu 24.04; "
               "see tools/REPRO/README.MD.")
    if sys.version_info < (3, 8):
        die(2, "Python 3.8 or newer is required.")

    out = a.out.resolve()
    if os.path.lexists(out):
        die(2, f"--out already exists: {out}. Give a fresh directory.")
    if out == ROOT or ROOT in out.parents:
        die(2, "--out must be outside the repository so build output cannot dirty the tree.")
    if a.drivers_only and a.compare:
        die(2, "--drivers-only and --compare cannot be combined: the packet is not built.")
    if a.compare and not a.watcom:
        die(2, "--compare needs --watcom: the packet must be built before it can be compared.")
    if a.compare and not a.compare.is_file():
        die(2, f"--compare file not found: {a.compare}")
    if a.deps and a.fetch:
        die(2, "give either --deps or --fetch, not both.")
    if not a.deps and not a.fetch:
        die(2, "no dependency input. Give --deps DIR (already materialized) or --fetch to download "
               "the locked commit from GitHub. Nothing was fetched.")
    if a.deps and not a.deps.is_dir():
        die(2, f"--deps is not a directory: {a.deps}")

    dosbox = Path(a.dosbox or shutil.which("dosbox-x") or "")
    if not dosbox.is_file() or not os.access(str(dosbox), os.X_OK):
        die(2, "DOSBox-X not found. Install dosbox-x or give --dosbox PATH.")
    dosbox = dosbox.resolve()

    watcom = None
    if a.watcom and not a.drivers_only:
        watcom = a.watcom.resolve()
        if not (watcom / "binl" / "wcl").is_file() or not (watcom / "h").is_dir():
            die(2, f"--watcom must contain binl/wcl and h/ (Open Watcom 1.9): {watcom}")

    head = git("rev-parse", "--verify", "-q", "HEAD^{commit}")
    if head.returncode != 0:
        die(2, "the repository has no commit to build from (not a git checkout?).")
    sha = head.stdout.strip()
    dirty = git("status", "--porcelain", "--untracked-files=all", "--", *DIRTY_PATHS).stdout.splitlines()
    if dirty and not a.allow_dirty:
        die(2, "uncommitted changes under driver source paths. The source view and the HPXY overlays "
               "come from committed bytes, so these edits would not match the build:\n    "
               + "\n    ".join(dirty) + "\nCommit them, or pass --allow-dirty to build anyway.")
    if dirty:
        print("WARNING: --allow-dirty: building with uncommitted driver-source changes:")
        for line in dirty:
            print("    " + line)

    # Pins come from the repository, never invented here.
    ex = runpy.run_path(str(EXNEXT))
    drivers_pin = ex["DRIVERS"]
    profiles = runpy.run_path(str(MODEPROF))["PROFILES"]
    mode_driver = {m: profiles[m]["driver"] for m in MODES}
    if set(mode_driver.values()) | {HPXY} != set(drivers_pin):
        die(2, "driver names in MODEPROF.PY and EXNEXT.PY disagree; refusing to continue.")

    if a.lock:
        lock = a.lock.resolve()
        if not lock.parent.is_dir():
            die(2, f"--lock directory does not exist: {lock.parent}")
    else:
        lock = out / "emu.lock"
        print("WARNING: no --lock given. Using a private OUT/emu.lock, which does not coordinate with "
              "other tasks on this machine. Pass the shared lease with --lock.")
    out.mkdir(parents=True)
    ctx = {"out": out, "logs": out / "logs", "lock": lock}
    results = []

    print(f"REPRO {PACKET} rebuild from commit {sha}")
    print(f"  out: {out}")
    print(f"  dosbox: {dosbox}")
    print(f"  lock: {lock}")

    print("[1/6] dependencies (locked commit, file hashes and sizes)")
    if a.deps:
        deps = a.deps.resolve()
    else:
        deps = out / "deps"
        step(ctx, "fetch", [PY, "-B", str(DEPS_PY), "fetch", "--lock", str(DEPS_LOCK),
                            "--out", str(out / "depgit")], timeout=1800)
        step(ctx, "materialize", [PY, "-B", str(DEPS_PY), "materialize", "--lock", str(DEPS_LOCK),
                                  "--repo", str(out / "depgit"), "--out", str(deps)])
    step(ctx, "verify", [PY, "-B", str(DEPS_PY), "verify", "--lock", str(DEPS_LOCK), "--deps", str(deps)])

    print("[2/6] source view at the committed HEAD, profile display")
    view = out / "view"
    step(ctx, "view", [PY, "-B", str(DEPS_PY), "view", "--lock", str(DEPS_LOCK), "--deps", str(deps),
                       "--source-repo", str(ROOT), "--source-commit", sha, "--profile", "display",
                       "--out", str(view)])

    print("[3/6] emulator builds, one at a time under the lease and watchdog")
    built = {}
    for mode in MODES:
        drv = mode_driver[mode]
        outdir = out / "build" / mode
        emulate(ctx, "build-" + mode, [PY, "-B", str(view / "src/tandysw/BUILDCALC.PY"),
                                       "--repo", str(view), "--dosbox", str(dosbox),
                                       "--mode", mode, "--out", str(outdir)])
        built[drv] = outdir / drv
    hpxy_dir = out / "build" / "hpxy"
    emulate(ctx, "build-hpxy", [PY, "-B", str(BUILDRV), "--repo", str(view), "--dosbox", str(dosbox),
                                "--lease", str(lock), "--out", str(hpxy_dir)])
    built[HPXY] = hpxy_dir / HPXY
    for name, path in built.items():
        if not path.is_file():
            die(4, f"expected driver not produced: {path}")

    print("[4/6] six drivers against the size and CRC32 pins in tools/FONTPACK/EXNEXT.PY")
    drv_dir = out / "drv"
    drv_dir.mkdir()
    drivers_ok = True
    for name in [mode_driver[m] for m in MODES] + [HPXY]:
        data = built[name].read_bytes()
        pin_size, pin_crc = drivers_pin[name]
        if (len(data), crc32(data)) == (pin_size, pin_crc):
            print(f"IDENTICAL {name} {fmt(len(data))} bytes")
            (drv_dir / name).write_bytes(data)
            results.append(("driver", name, "IDENTICAL"))
        else:
            drivers_ok = False
            print(f"DIFFERS {name} {fmt(len(data))} bytes built, {fmt(pin_size)} pinned; "
                  f"CRC32 {crc32(data):08x} built, {pin_crc:08x} pinned")
            results.append(("driver", name, "DIFFERS"))
    if not drivers_ok:
        finish(ctx, results, 1, "driver mismatch: the installer packet was not built.")

    print("[5/6] installer packet")
    if a.drivers_only:
        print("    skipped: --drivers-only given.")
    elif watcom is None:
        print("    SKIPPED: no --watcom given, so FIXXT.EXE, SETUP.EXE and WXTEXRC.ZIP were not built.")
    else:
        env = watcom_env(watcom)
        ver = watcom_version(watcom, env)
        if ver != "1.9":
            print(f"WARNING: Open Watcom version {ver or 'not read'} found; 1.9 is expected. "
                  "FIXXT.EXE and SETUP.EXE bytes will probably differ.")
        else:
            print("    Open Watcom 1.9 detected.")
        pkt = out / "pkt"
        native = pkt / "native"
        step(ctx, "stage", [PY, "-B", str(EXNEXT), "stage", "--drivers", str(drv_dir), "--out", str(pkt)])
        wc = str(watcom / "binl" / "wcl")
        step(ctx, "wcl-fixxt", [wc, "-zq", "-bt=dos", "-0", "-os", "-ms", "-k8192",
                                "-fe=FIXXT.EXE", "FIXXT.C"], env=env, cwd=str(native), timeout=600)
        step(ctx, "bind", [PY, "-B", str(EXNEXT), "bind", "--out", str(pkt)])
        step(ctx, "wcl-setup", [wc, "-zq", "-bt=dos", "-0", "-os", "-ml", "-zc",
                                "-fe=SETUP.EXE", "SETUP.C"], env=env, cwd=str(native), timeout=600)
        step(ctx, "pack", [PY, "-B", str(EXNEXT), "pack", "--out", str(pkt)])
        step(ctx, "audit", [PY, "-B", str(EXNEXT), "audit", "--out", str(pkt)])
        built_zip = pkt / PACKET
        b = built_zip.read_bytes()
        print(f"BUILT {PACKET} {fmt(len(b))} bytes sha256 {sha256(b)}")
        results.append(("packet", PACKET, "BUILT"))

        print("[6/6] comparison with a published ZIP")
        if a.compare:
            same = compare(built_zip, a.compare, results)
            finish(ctx, results, 0 if same else 1, None)
        print("    no --compare given: the packet is built but not compared with any published ZIP.")

    finish(ctx, results, 0, None)


def finish(ctx, results, code, note):
    summary = {"exit": code, "results": [{"kind": k, "name": n, "verdict": v} for k, n, v in results]}
    (ctx["out"] / "summary.json").write_text(json.dumps(summary, indent=1) + "\n")
    counts = {}
    for _, _, v in results:
        counts[v] = counts.get(v, 0) + 1
    print("SUMMARY: " + ", ".join(f"{k} {v}" for k, v in sorted(counts.items())))
    if note:
        print("REPRO: " + note)
    print("Scope: this shows the binaries come from this committed source with the pinned inputs. "
          "It does not prove runtime behaviour or hardware compatibility.")
    print("exit " + str(code))
    sys.exit(code)


if __name__ == "__main__":
    main()
