#!/usr/bin/env python3
"""Compare the linked HPXY strip commit to an independent four-bank oracle."""
import argparse
from importlib.machinery import SourceFileLoader
from pathlib import Path
import random
import re
from struct import pack, unpack_from

from unicorn import UC_ARCH_X86, UC_HOOK_CODE, UC_MODE_16, Uc
import unicorn.x86_const as R

PACK = SourceFileLoader("hppack", str(Path(__file__).with_name("HPPACKCHECK.PY"))).load_module()
VRAM, DATA = 0xb8000, 0x10000


def fixture(path):
    path = Path(path)
    src = path / "renderer/EGA"
    listing = (src / "TSOFT.LST").read_text(encoding="latin1")
    linkmap = (src / "TSOFT.MAP").read_text(encoding="latin1")
    code = PACK.ne_code((path / "HPXY.DRV").read_bytes())
    proc = PACK.address(listing, "xy_commit_rect proc near")
    end = PACK.address(listing, "xy_commit_rect endp")
    view = code[proc:end]
    stage_at = re.search(b"\xbe(..)\x03\x36(..)\xb8\x00\xb8",view,re.S)
    assert stage_at
    stage, consumed = [unpack_from("<H", x)[0] for x in stage_at.groups()]

    def data(name):
        m = re.search(rf"^ *[0-9A-F]{{4}}:([0-9A-F]+)\s+{name}[ \t]*$",linkmap,re.M)
        if not m:
            raise ValueError(f"Missing map symbol {name}")
        return DATA+int(m[1],16)
    xpos, ypos, base = [data(name) for name in ("hp_left","hp_top","hp_bytes")]
    assert DATA+consumed == data("hp_stage_read")
    u = Uc(UC_ARCH_X86,UC_MODE_16)
    u.mem_map(0,1024*1024)
    u.mem_write(0,code)
    count = [0]
    u.hook_add(UC_HOOK_CODE, lambda *_: count.__setitem__(0,count[0]+1))

    def test(screen,payload,left,top,origin,y,c,rows,cols):
        u.mem_write(VRAM,screen)
        start = 8
        u.mem_write(DATA+stage+start,payload)
        for addr,value in ((xpos,left),(ypos,top),(base,origin),(DATA+consumed,start)):
            u.mem_write(addr,pack("<H",value))
        regs = ((R.UC_X86_REG_AX,y),(R.UC_X86_REG_BX,y+rows),(R.UC_X86_REG_CX,c),
                (R.UC_X86_REG_DX,c+cols),(R.UC_X86_REG_DI,17),(R.UC_X86_REG_SI,33),
                (R.UC_X86_REG_BP,41),(R.UC_X86_REG_ES,0x2999),(R.UC_X86_REG_DS,0x1000))
        for reg,value in regs+((R.UC_X86_REG_SS,0x7000),(R.UC_X86_REG_SP,0xfe00),
                               (R.UC_X86_REG_EFLAGS,0x602)):
            u.reg_write(reg,value)
        stop = 0xff00
        u.mem_write(0x7fe00,pack("<H",stop))
        count[0] = 0
        u.emu_start(proc,stop,count=60000)
        assert u.reg_read(R.UC_X86_REG_IP) == stop
        assert u.reg_read(R.UC_X86_REG_SP) == 0xfe02
        assert all(u.reg_read(reg) == value for reg,value in regs)
        assert bytes(u.mem_read(DATA+consumed,2)) == pack("<H",start+len(payload))
        return bytes(u.mem_read(VRAM,32768)),count[0]
    return test


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("reference",type=Path)
    p.add_argument("candidate",type=Path)
    a = p.parse_args()
    tests = [fixture(a.reference),fixture(a.candidate)]
    rng = random.Random(8088)
    screen = rng.randbytes(32768)
    count = [0,0]
    wraps = 0
    for i in range(512):
        left,top = 8*rng.randrange(41),4*rng.randrange(15)
        origin = left//2 + (top//4)*160
        rows = rng.choice((1,2,3,4,5,8,12,199,200))
        cols = rng.randrange(1,min(41,2808//(4*rows)+1))
        y = top+rng.randrange(201-rows)
        c = left//8+rng.randrange(41-cols)
        payload = rng.randbytes(rows*cols*4)
        expected = bytearray(screen)
        at = 0
        for row in range(y-top,y-top+rows):
            bank = (row % 4) * 8192
            start = (origin + (row // 4)*160 + (c-left//8)*4) % 8192
            wraps += start+cols*4 > 8192
            for col in range(cols*4):
                expected[bank+(start+col)%8192] = payload[at]
                at += 1
        for side,test in enumerate(tests):
            actual,n = test(screen,payload,left,top,origin,y,c,rows,cols)
            assert actual == expected, (i,side,y,c,rows,cols)
            count[side] += n
    assert wraps and count[1] < count[0]
    print(f"512 linked strip commits match the independent VRAM oracle ({wraps} row bank wraps).")
    print("Executed instructions across the matrix (old, new):",count)


if __name__ == "__main__":
    main()
