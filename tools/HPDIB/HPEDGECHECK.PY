#!/usr/bin/env python3
"""Exercise the linked HPXY pan, commits and CRTC I/O on a patterned shadow."""
import re
import sys
from pathlib import Path
from struct import pack, unpack_from

from unicorn import Uc, UC_ARCH_X86, UC_MODE_16, UC_HOOK_CODE, UC_HOOK_INSN, UC_HOOK_MEM_WRITE
import unicorn.x86_const as x86

BANK = 8192
VRAM = 0xb8000
DATA = 0x10000
SHADOW = [
    bytes(((x * 73 + y * 29) ^ (x * 13 ^ y * 37) >> 1) & 255 for x in range(320))
    for y in range(256)
]


def check_geometry():
    """Prove every one-axis hop only replaces the claimed departing edge."""
    cases = 0
    for y in range(0, 57, 4):
        for x in range(0, 321, 8):
            old = (y // 4 * 160 + x // 2) % BANK
            for dx in (-8, 8):
                if not 0 <= x + dx <= 320:
                    continue
                col = x // 2 + (160 if dx > 0 else -4)
                start = y // 4 * 160 + col
                for row in range(50):
                    for byte in range(4):
                        prior = (start + row * 160 + byte - old) % BANK
                        if prior < 8000:
                            assert (prior % 160 < 4) if dx > 0 else (prior % 160 >= 156)
                cases += 1
            for dy in (-4, 4):
                if not 0 <= y + dy <= 56:
                    continue
                row = y // 4 + (50 if dy > 0 else -1)
                start = row * 160 + x // 2
                assert all((start + byte - old) % BANK >= 8000 for byte in range(160))
                cases += 1
    return cases


def check_linked(path):
    listing = (path / "renderer/EGA/TSOFT.LST").read_text(encoding="latin1")
    linkmap = (path / "renderer/EGA/TSOFT.MAP").read_text(encoding="latin1")
    raw = (path / "HPXY.DRV").read_bytes()
    ne = unpack_from("<I", raw, 0x3c)[0]
    table, align = (unpack_from("<H", raw, ne + i)[0] for i in (0x22, 0x32))
    sector, length = unpack_from("<HH", raw, ne + table)
    code = bytearray(raw[sector << align:(sector << align) + length])

    def off(regex, source):
        m = re.search(regex, source, re.M | re.I)
        assert m, regex
        return int(m[1], 16)

    def local(name):
        return DATA + off(r"^[ \t]+([0-9a-f]{4})[^\r\n]*[ \t]" + name + r" dw\b", listing)

    def symbol(segment, name):
        return off(r"^[ \t]*" + segment + r":([0-9a-f]{4})[ \t]+" + name + r"[ \t]*$", linkmap)

    start = off(r"^[ \t]+([0-9a-f]{4})[ \t]+hp_set proc far", listing)
    assert code[start + 8] == 0xbb
    code[start + 9:start + 11] = pack("<H", DATA // 16)
    calls = {}
    begin = listing.index("hp_step proc near") - 8
    end = listing.index("hp_set endp")
    for addr, action in re.findall(r"^[ \t]+([0-9a-f]{4})[^\r\n]*[ \t]call cursor_(hide|show)\b",
                                   listing[begin:end], re.M | re.I):
        calls[int(addr, 16)] = action
    assert len(calls) == 4
    cols = symbol("0001", "FlushColumns")
    full = symbol("0001", "FlushShadow")
    stage = DATA + symbol("000A", "hp_stage")
    enabled = DATA + symbol("000A", "enabled_flag")
    variables = {name: local("hp_" + name) for name in
                 ("left", "top", "bytes", "stage_count", "mode", "enabled", "fault", "delta")}
    u = Uc(UC_ARCH_X86, UC_MODE_16)
    u.mem_map(0, 0x100000)
    u.mem_write(0, bytes(code))
    u.mem_write(enabled, b"\x01")
    published = []
    gates = []
    replacements = []
    port_reads = 0
    depth = 0
    index = 0
    high = 0
    lit = True
    last_origin = 0

    def reg(name):
        return u.reg_read(getattr(x86, "UC_X86_REG_" + name))

    def set_reg(name, value):
        u.reg_write(getattr(x86, "UC_X86_REG_" + name), value)

    def get(name):
        return unpack_from("<H", u.mem_read(variables[name], 2))[0]

    def put(name, value):
        u.mem_write(variables[name], pack("<H", value))

    def physical_row(origin, row):
        return (row % 4) * BANK, (origin + row // 4 * 160) % BANK

    def screen(x, y, origin, upload):
        page = bytearray(4 * BANK) if upload else u.mem_read(VRAM, 4 * BANK)
        for row in range(200):
            bank, base = physical_row(origin, row)
            length = min(160, BANK - base)
            src = SHADOW[y + row][x // 2:x // 2 + 160]
            if upload:
                page[bank + base:bank + base + length] = src[:length]
                page[bank:bank + 160 - length] = src[length:]
            else:
                actual = page[bank + base:bank + base + length] + page[bank:bank + 160 - length]
                assert actual == src, (x, y, row, origin)
        if upload:
            u.mem_write(VRAM, bytes(page))

    def hook(uc, ip, length, unused):
        nonlocal depth
        if ip in calls:
            assert code[ip] == 0x9a and length == 5
            depth += 1 if calls[ip] == "hide" else -1
            assert depth >= 0
            set_reg("IP", ip + length)
        elif ip in (cols, full):
            assert depth > 0
            if ip == cols:
                first, last, left, right = (reg(r) for r in ("AX", "BX", "CX", "DX"))
                segment = b"".join(SHADOW[y][4 * left:4 * right] for y in range(first, last))
                count = get("stage_count")
                assert count + len(segment) <= 2816
                u.mem_write(stage + count, segment)
                put("stage_count", count + len(segment))
                replacements.append(len(segment))
            else:
                assert not lit
                screen(get("left"), get("top"), get("bytes"), True)
                replacements.append(32000)
            sp = reg("SP")
            set_reg("IP", unpack_from("<H", u.mem_read(reg("SS") * 16 + sp, 2))[0])
            set_reg("SP", sp + 2)

    def read(uc, port, size, unused):
        nonlocal port_reads
        assert port == 0x3da and size == 1
        v = 8 * (port_reads % 2)
        port_reads += 1
        return v

    def write(uc, port, size, value, unused):
        nonlocal index, high, lit, last_origin
        assert size == 1
        if port == 0x3d8:
            lit = bool(value & 8)
            gates.append(lit)
        elif port == 0x3d4:
            index = value
        elif port == 0x3d5 and index == 12:
            high = value
        elif port == 0x3d5 and index == 13:
            last_origin = (high * 256 + value) * 2
            assert last_origin == get("bytes")
            screen(get("left"), get("top"), last_origin, False)
            published.append((get("left"), get("top")))

    def video(uc, access, address, size, value, unused):
        if not lit:
            return
        dx = get("delta")
        for i in range(size):
            old = (address + i - VRAM - last_origin) % BANK
            if old < 8000:
                assert (dx == 8 and old % 160 < 4) or (dx == 0xfff8 and old % 160 >= 156)

    u.hook_add(UC_HOOK_CODE, hook)
    u.hook_add(UC_HOOK_INSN, read, None, 1, 0, x86.UC_X86_INS_IN)
    u.hook_add(UC_HOOK_INSN, write, None, 1, 0, x86.UC_X86_INS_OUT)
    u.hook_add(UC_HOOK_MEM_WRITE, video, None, VRAM, VRAM + 4 * BANK - 1)

    def run(initial, target, expected, *, guard=False, fault=False):
        nonlocal last_origin, lit, port_reads
        published.clear()
        gates.clear()
        replacements.clear()
        port_reads = 0
        lit = True
        assert depth == 0
        for n, v in (("SS", 0x7000), ("SP", 0xfe00), ("CS", 0), ("DS", 0),
                     ("AX", target[0] & 0xffff), ("DX", target[1] & 0xffff),
                     ("IP", start), ("EFLAGS", 0x202)):
            set_reg(n, v)
        last_origin = (initial[0] // 2 + initial[1] // 4 * 160) % BANK
        put("left", initial[0])
        put("top", initial[1])
        put("bytes", last_origin)
        put("mode", 0x1b)
        put("enabled", 1)
        put("fault", int(fault))
        screen(*initial, last_origin, True)
        u.mem_write(0x7fe00, pack("<HH", 0xff00, 0))
        u.emu_start(start, 0xff00, count=400000)
        assert reg("IP") == 0xff00 and reg("SP") == 0xfe04
        assert lit and depth == 0
        assert published == expected, published
        assert bool(gates) == guard, gates
        if not guard:
            assert all(n in (640, 800) for n in replacements), replacements

    run((0, 0), (0, 0), [])
    run((0, 0), (8, 0), [(8, 0)])
    run((8, 0), (8, 4), [(8, 4)])
    run((8, 4), (40, 4), [(16, 4), (24, 4), (32, 4), (40, 4)])
    run((40, 4), (0, 0), [(40, 0), (32, 0), (24, 0), (16, 0), (8, 0), (0, 0)])
    run((256, 40), (320, 56), [(256, y) for y in range(44, 57, 4)] +
                              [(x, 56) for x in range(264, 321, 8)])
    run((320, 56), (256, 40), [(320, y) for y in range(52, 39, -4)] +
                              [(x, 40) for x in range(312, 255, -8)])
    run((8, 4), (-1, -1), [(8, 0), (0, 0)])
    run((312, 52), (400, 72), [(312, 56), (320, 56)])
    run((0, 0), (72, 0), [(72, 0)], guard=True)
    run((320, 4), (0, 56), [(0, 56)], guard=True)
    run((0, 0), (0, 20), [(0, 20)], guard=True)
    run((0, 0), (32, 0), [(8, 0), (32, 0)], guard=True, fault=True)
    print("13 linked mode/port runs: exact patterned frame at each CRTC publish; expected guard and edge writes.")


if __name__ == "__main__":
    print(f"{check_geometry()} one-axis four-bank transitions satisfy the visible-edge invariant.")
    check_linked(Path(sys.argv[1]))
