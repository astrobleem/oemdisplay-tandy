#!/usr/bin/env python3
"""Exercise actual assembled HPXY conversion instructions (requires Unicorn)."""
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


def fixture(out, candidate):
    listing = (out / "renderer/EGA/TSOFT.LST").read_text(encoding="latin1")
    code = ne_code((out / "HPXY.DRV").read_bytes())
    start = address(listing, "xyc_group:")
    end = address(listing, "xyc_next:")
    if candidate:
        # Compare from its real call site, including the near call and return.
        if code[start] != 0xE8:
            raise ValueError("Candidate does not call the converter")
        stop = start + 3
    else:
        tail = re.search(r"^\s+([0-9A-F]{4})\s+83 7E EE 00\s+cmp word ptr ss:", listing[
            listing.index("xyc_group:"):listing.index("xyc_next:")], re.M)
        if not tail:
            raise ValueError("No HPXY conversion boundary")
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


def run(f, p, offset):
    cpu, start, stop, counter = f
    for reg, value in ((UC_X86_REG_DS, 0x1000), (UC_X86_REG_ES, 0xb800),
        (UC_X86_REG_SS, 0x7000), (UC_X86_REG_SP, 0xff00), (UC_X86_REG_SI, 32),
        (UC_X86_REG_DI, offset), (UC_X86_REG_CX, 0x1d), (UC_X86_REG_EFLAGS, 2)):
        cpu.reg_write(reg, value)
    for i, b in enumerate(p):
        cpu.mem_write(0x10020 + 80 * i, bytes([b]))
    dst = 0xb8000 + offset
    cpu.mem_write(dst - 1, b"\x9b" * 6)
    counter[0] = 0
    cpu.emu_start(start, stop, count=512)
    assert cpu.reg_read(UC_X86_REG_SI) == 32
    assert cpu.reg_read(UC_X86_REG_DI) == offset + 4
    assert cpu.reg_read(UC_X86_REG_CX) == 0x1d
    assert cpu.reg_read(UC_X86_REG_SP) == 0xff00
    b = bytes(cpu.mem_read(dst - 1, 6))
    assert b[0] == b[-1] == 0x9b
    return b[1:-1], counter[0]


def oracle(p):
    n = [sum(((p[i] >> bit) & 1) * w for i, w in enumerate((4, 2, 1, 8)))
         for bit in range(7, -1, -1)]
    return bytes((n[k] << 4) | n[k + 1] for k in range(0, 8, 2))


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("reference", type=Path)
    ap.add_argument("candidate", type=Path)
    args = ap.parse_args()
    baseline, preview = fixture(args.reference, False), fixture(args.candidate, True)
    rng = random.Random(8088)
    cases = [bytes([x, x, x, x]) for x in range(256)]
    cases += [bytes(x if i == p else 0 for i in range(4))
              for p in range(4) for x in range(256)]
    cases += [bytes(rng.randrange(256) for _ in range(4)) for _ in range(4096)]
    counts = set()
    for i, case in enumerate(cases):
        offset = (i % 4) * 8192 + 1 + (i % 20)
        a, na = run(baseline, case, offset)
        b, nb = run(preview, case, offset)
        assert a == b == oracle(case), (case.hex(), a.hex(), b.hex())
        counts.add((na, nb))
    print(f"{len(cases)} packed groups match baseline and independent pixel oracle.")
    print("Emulated instructions per group (legacy, preview):", sorted(counts))
    print("Instruction counts are not machine timings or Windows runtime results.")


if __name__ == "__main__":
    main()
