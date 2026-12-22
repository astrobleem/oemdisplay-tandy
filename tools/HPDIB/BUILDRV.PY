#!/usr/bin/env python3
"""Build the current HPXY driver from the pinned external Windows DDK view.

Historical DIB-only BUILD.PY and accepted packages are separate. This builds
HPXY.DRV from source, checks the real-mode driver memory ceiling, and never
installs or publishes. Obtain the shared emulator slot before invoking it.
"""
import argparse
from contextlib import contextmanager
import json
import hashlib
from importlib.machinery import SourceFileLoader
import os
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[2]
SHIPPED = "42131bc4e8a131c3e2b7ab927fe4bc640d9b816c8377a1ca9aea5a3bd6fd4bfc"
LIMIT = 127531


def load(name, path):
    return SourceFileLoader(name, str(path)).load_module()


@contextmanager
def shared_slot(path):
    """Lock the existing shared file; do not create a private substitute."""
    with path.open("rb+") as lock:
        if os.name == "nt":
            import msvcrt
            msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
        else:
            import fcntl
            fcntl.lockf(lock, fcntl.LOCK_EX | fcntl.LOCK_NB, 1)
        # Closing the owned descriptor releases the lock, even on failure.
        yield


def ne_minimum(raw):
    ne = struct.unpack_from("<I", raw, 0x3c)[0]
    if raw[ne:ne + 2] != b"NE":
        raise ValueError("Expected a Windows NE driver")
    count = struct.unpack_from("<H", raw, ne + 0x1c)[0]
    table = ne + struct.unpack_from("<H", raw, ne + 0x22)[0]
    return sum(struct.unpack_from("<H", raw, table + i * 8 + 6)[0] or 65536
               for i in range(count))


def build(args):
    view, out = args.repo.resolve(), args.out.resolve()
    overlays = ROOT / "src/hpxydib"
    b = load("hpxy_base", view / "src/tandysw/BUILD88.PY")
    xr = load("hpxy_xr", ROOT / "experiments/XYRRECT/XRPATCH.PY")
    dib = load("hpxy_dib", overlays / "DIB.PY")
    bounds = load("hpxy_bounds", overlays / "HPBOUNDS.PY")
    compact = load("hpxy_packing", overlays / "COMPACT.PY")
    cursor = load("hpxy_cursor", overlays / "CURFAST.PY")
    pan = load("hpxy_pan", overlays / "HPPANROW.PY")
    edge_pan = load("hpxy_edge_pan", overlays / "HPSTROBE.PY") if args.edge_pan else None
    prepare, run = b.baseline.prepare, b.bounded_run
    state = {}

    def capture(*pos, **kw):
        renderer, resources = prepare(*pos, **kw)
        if state:
            raise RuntimeError("Repeated HPXY staging")
        state["renderer"] = renderer
        return renderer, resources

    def invoke(*pos, **kw):
        if not state.get("patched"):
            renderer = state["renderer"]
            xr.patch(renderer, batch=False)
            dib.patch(renderer)
            bounds.port(renderer)
            if not args.reference:
                for name, transform in (("TSOFT.ASM", compact.transform),
                                        ("TSOFT.ASM", pan.transform),
                                        ("TCURSOR.ASM", cursor.transform)):
                    p = renderer / "EGA" / name
                    p.write_bytes(transform(p.read_bytes()))
                if edge_pan is not None:
                    p = renderer / "EGA" / "TSOFT.ASM"
                    p.write_bytes(edge_pan.transform(p.read_bytes()))
            state["patched"] = True
        return run(*pos, **kw)

    b.baseline.prepare, b.bounded_run = capture, invoke
    argv = sys.argv
    sys.argv = ["BUILD88.PY", "--repo", str(view), "--out", str(out),
                "--dosbox", str(args.dosbox.resolve()), "--mode", "320x200x16",
                "--ui-profile", "compact320"]
    try:
        with shared_slot(args.lease):
            b.main()
    finally:
        sys.argv = argv
        b.baseline.prepare, b.bounded_run = prepare, run
    driver = out / "TANDY88.DRV"
    raw = driver.read_bytes()
    minimum = ne_minimum(raw)
    if minimum > LIMIT:
        raise ValueError(f"HPXY NE minimum {minimum} exceeds {LIMIT}")
    if args.reference and hashlib.sha256(raw).hexdigest() != SHIPPED:
        raise ValueError("Native reference differs from shipped HPXY")
    # BUILD88 selects the resource profile and writes its conventional name.
    # HPXY.DRV is the single separately named output of this producer.
    driver.rename(out / "HPXY.DRV")
    # BUILD88 records base fixed-profile prep. Do not present that report as
    # evidence of the subsequently overlaid HPXY behavior.
    result = out / "RESULT.json"
    info = json.loads(result.read_text())
    description = "experimental lit-edge candidate" if args.edge_pan else "real-mode source build"
    info.update(candidate=f"HPXY 640x256 {description}",
                runtime="NOT_TESTED", shipped_bytes_unchanged=True,
                driver="HPXY.DRV", logical=[640, 256], viewport=[320, 200],
                ne_minimum_bytes=minimum, ne_limit_bytes=LIMIT)
    result.write_text(json.dumps(info, indent=2) + "\n")
    print(f"HPXY.DRV: {len(raw):,} file bytes; {minimum:,}/{LIMIT:,} NE minimum allocation bytes")
    print("Native source build and ISA audit passed; no Windows or EX runtime checks.")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--repo", type=Path, required=True, help="Pinned external build view")
    p.add_argument("--dosbox", type=Path, required=True)
    p.add_argument("--lease", type=Path, required=True, help="Existing shared emulator lease")
    p.add_argument("--out", type=Path, required=True, help="Fresh output directory")
    p.add_argument("--reference", action="store_true", help="Rebuild exact shipped driver for comparison")
    p.add_argument("--edge-pan", action="store_true", help="Optional lit-edge Hardware panning; tested on Tandy 1000 EX")
    args = p.parse_args()
    if args.reference and args.edge_pan:
        p.error("--reference and --edge-pan cannot be combined")
    sys.path.insert(0, str(args.repo.resolve() / "src/tandysw"))
    try:
        build(args)
    finally:
        sys.path.pop(0)


if __name__ == "__main__":
    main()
