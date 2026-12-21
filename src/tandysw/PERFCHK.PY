#!/usr/bin/env python3
"""Exercise actual assembled fixed-mode conversion instructions (requires Unicorn)."""
from pathlib import Path
import argparse
import random
import re
from struct import unpack_from
from unicorn import Uc, UC_ARCH_X86, UC_MODE_16, UC_HOOK_CODE
from unicorn.x86_const import (UC_X86_REG_CX, UC_X86_REG_DI, UC_X86_REG_DS,
    UC_X86_REG_ES, UC_X86_REG_SI, UC_X86_REG_SP, UC_X86_REG_SS, UC_X86_REG_EFLAGS)


def ne_code(raw):
    ne = unpack_from("<I", raw, 0x3c)[0]
    if raw[ne:ne + 2] != b"NE":
        raise ValueError("Not a Windows NE driver")
    seg, align = (unpack_from("<H", raw, ne + i)[0] for i in (0x22, 0x32))
    sector, size = unpack_from("<HH", raw, ne + seg)
    start = sector << align
    return raw[start:start + (size or 65536)]


def address(text, label):
    match = re.search(r"^\s+([0-9A-F]{4})\s+" + re.escape(label), text, re.M)
    if not match:
        raise ValueError("Missing MASM listing label: " + label)
    return int(match[1], 16)


def fixture(out, candidate, driver="TANDY88.DRV"):
    listing = (out / "renderer/EGA/TSOFT.LST").read_text(encoding="latin1")
    code = ne_code((out / driver).read_bytes())
    start = address(listing, "flush_byte:")
    end = address(listing, "flush_next_row:")
    if candidate:
        # Compare from its real call site, including the near call and return.
        if code[start] != 0xE8:
            raise ValueError("Candidate does not call the converter")
        stop = start + 3
    else:
        # The body ends immediately before INC SI, DEC CX, JZ ..., JMP ...
        tail = re.search(r"^\s+([0-9A-F]{4})\s+46\s+inc si", listing[
            listing.index("flush_byte:"):listing.index("flush_next_row:")], re.M)
        if not tail:
            raise ValueError("No baseline conversion boundary")
        stop = int(tail[1], 16)
    if not start < stop < end:
        raise ValueError("Unexpected flush structure")
    cpu = Uc(UC_ARCH_X86, UC_MODE_16)
    cpu.mem_map(0, 1024 * 1024)
    cpu.mem_write(0, code)
    instructions = [0]
    def step(_cpu, _address, _size, _data):
        instructions[0] += 1
    cpu.hook_add(UC_HOOK_CODE, step)
    return cpu, start, stop, instructions


def run(f, p, offset, plane_bytes=40, packed=4):
    cpu, start, stop, counter = f
    for reg, value in ((UC_X86_REG_DS, 0x1000), (UC_X86_REG_ES, 0xb800),
        (UC_X86_REG_SS, 0x7000), (UC_X86_REG_SP, 0xff00), (UC_X86_REG_SI, 32),
        (UC_X86_REG_DI, offset), (UC_X86_REG_CX, 0x1d), (UC_X86_REG_EFLAGS, 2)):
        cpu.reg_write(reg, value)
    for i, b in enumerate(p):
        cpu.mem_write(0x10020 + plane_bytes * i, bytes([b]))
    dst = 0xb8000 + offset
    cpu.mem_write(dst - 1, b"\x9b" * (packed+2))
    counter[0] = 0
    cpu.emu_start(start, stop, count=512)
    assert cpu.reg_read(UC_X86_REG_SI) == 32
    assert cpu.reg_read(UC_X86_REG_DI) == offset + packed
    assert cpu.reg_read(UC_X86_REG_CX) == 0x1d
    assert cpu.reg_read(UC_X86_REG_SP) == 0xff00
    b = bytes(cpu.mem_read(dst - 1, packed+2))
    assert b[0] == b[-1] == 0x9b
    return b[1:-1], counter[0]


def oracle(p):
    n = [sum(((p[i] >> bit) & 1) * w for i, w in enumerate((4, 2, 1, 8)))
         for bit in range(7, -1, -1)]
    return bytes((n[k] << 4) | n[k + 1] for k in range(0, 8, 2))


def oracle_2bpp(planes):
    pix = [((planes[0] >> bit) & 1) | (((planes[1] >> bit) & 1) << 1)
           for bit in range(7, -1, -1)]
    return bytes(sum(pix[k+i] << (6-2*i) for i in range(4)) for k in (0,4))


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("reference", type=Path)
    ap.add_argument("candidate", type=Path)
    ap.add_argument("--width", type=int, choices=(160,320), default=320)
    ap.add_argument("--four-color", action="store_true")
    args = ap.parse_args()
    if args.four_color and args.width != 320:
        ap.error("only the 320-pixel four-color packed mode is supported")
    driver = "TNDY3204.DRV" if args.four_color else ("TNDY160.DRV" if args.width == 160 else "TANDY88.DRV")
    baseline, preview = fixture(args.reference, False, driver), fixture(args.candidate, True, driver)
    rng = random.Random(8088)
    cases = [bytes([x, x, x, x]) for x in range(256)]
    cases += [bytes(x if i == p else 0 for i in range(4))
              for p in range(4) for x in range(256)]
    cases += [bytes(rng.randrange(256) for _ in range(4)) for _ in range(4096)]
    if args.four_color:
        cases = [(lo, hi) for lo in range(256) for hi in range(256)]
    packed = 2 if args.four_color else 4
    counts = set()
    for i, case in enumerate(cases):
        offset = (i % (2 if args.width == 160 or args.four_color else 4)) * 8192 + 1 + (i % 20)
        a, na = run(baseline, case, offset, args.width//8, packed)
        b, nb = run(preview, case, offset, args.width//8, packed)
        assert a == b == (oracle_2bpp(case) if args.four_color else oracle(case)), (case, a.hex(), b.hex())
        counts.add((na, nb))
    print(f"{len(cases)} packed groups match baseline and independent pixel oracle.")
    print("Emulated instructions per group (legacy, preview):", sorted(counts))
    print("Instruction counts are not machine timings or Windows runtime results.")


if __name__ == "__main__":
    main()
