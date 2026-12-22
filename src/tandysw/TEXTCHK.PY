#!/usr/bin/env python3
"""Run the linked StrBlt and ExtTextOut bounds with synthetic GDI inputs."""
from pathlib import Path
from struct import pack, pack_into, unpack
import argparse
import random
import re
from unicorn import UC_ARCH_X86, UC_MODE_16, Uc
from unicorn.x86_const import (
    UC_X86_REG_AX, UC_X86_REG_BP, UC_X86_REG_BX, UC_X86_REG_CX, UC_X86_REG_DI,
    UC_X86_REG_DS, UC_X86_REG_DX, UC_X86_REG_EFLAGS, UC_X86_REG_ES, UC_X86_REG_IP,
    UC_X86_REG_SI, UC_X86_REG_SP, UC_X86_REG_SS,
)
from importlib.machinery import SourceFileLoader

helper = SourceFileLoader("perfchk", str(Path(__file__).with_name("PERFCHK.PY"))).load_module()


class Bounds:
    def __init__(self, build, extended=True, driver="TANDY88.DRV"):
        self.extended = extended
        export = "ExtTextOut" if extended else "StrBlt"
        build = Path(build)
        listing = (build / "renderer/EGA/TSOFT.LST").read_text(encoding="latin1")
        start = helper.address(listing, f"T{export}_render:")
        begin_call = listing.index(f"    cCall R{export},")
        # Stop after the bounds macro and before the unchanged renderer call.
        stop = int(re.search(r"^\s+([0-9A-F]{4})\s+[0-9A-F]{2} ", listing[begin_call:], re.M)[1], 16)
        assert stop > start
        self.start, self.stop = start, stop
        self.cpu = Uc(UC_ARCH_X86, UC_MODE_16)
        self.cpu.mem_map(0, 1024 * 1024)
        self.cpu.mem_write(0, helper.ne_code((build / driver).read_bytes()))

    def __call__(self, count, clip, op=(0,0,0,0), opts=0, x=100, y=40,
                 fixed=0, widths=(5, 7, 10), ch=65, default=1, spacing=(0, 0, 0, 0),
                 bk=1, dx=None, dirty=1, accel=0):
        cpu = self.cpu
        bp, sp = 0x8000, 0x7000
        regs = (UC_X86_REG_AX, UC_X86_REG_BX, UC_X86_REG_CX, UC_X86_REG_DX,
                UC_X86_REG_SI, UC_X86_REG_DI, UC_X86_REG_ES)
        for i, reg in enumerate(regs, 1):
            cpu.reg_write(reg, i * 0x111)
        for reg, value in ((UC_X86_REG_DS,0x1000),(UC_X86_REG_SS,0x7000),
                           (UC_X86_REG_SP,sp),(UC_X86_REG_BP,bp),(UC_X86_REG_EFLAGS,2)):
            cpu.reg_write(reg, value)
        frame = bytearray(0x40)
        def w(o, v):
            pack_into("<H", frame, o, v & 0xffff)
        def p(o, off, seg=0x2000):
            w(o, off)
            w(o+2, seg)
        # ExtTextOut adds ten bytes before the shared far Pascal arguments.
        delta = 10 if self.extended else 0
        if self.extended:
            w(0x06,opts)
            p(0x08,0x180)
            p(0x0c,0x1c0 if dx is not None else 0, 0x2000 if dx is not None else 0)
        p(0x06+delta,0x100)
        p(0x0a+delta,0x120)
        p(0x0e+delta,0x42)
        w(0x12+delta,count)
        p(0x14+delta,0x1a0 if count else 0xffff,0x2000 if count else 0)
        p(0x18+delta,0x160)
        w(0x1c+delta,y)
        w(0x1e+delta,x)
        cpu.mem_write(0x70000+bp, bytes(frame))
        cpu.mem_write(0x70000+bp-12, pack("<5H", 0x5555,0x5555,0x5555,0x5555,dirty))
        font = bytearray(0x90)
        for off, val in ((0,0x200),(0x53,400),(0x56,fixed),(0x58,9),(0x5d,max(widths))):
            pack_into("<H",font,off,val)
        font[0x5f:0x62] = bytes([65, 67, default])
        for i, width in enumerate(widths):
            pack_into("<H",font,0x76+i*4,width)
        cpu.mem_write(0x20000, bytes(font))
        form = bytearray(0x20)
        pack_into("<HH",form,0,9,0)
        pack_into("<H",form,8,400)
        pack_into("<H",form,15,accel)
        cpu.mem_write(0x20100, bytes(form))
        draw = bytearray(0x20)
        pack_into("<H",draw,2,bk)
        for off, val in zip((0x16,0x0c,0x0e,0x12), spacing):
            pack_into("<H",draw,off,val)
        cpu.mem_write(0x20120,bytes(draw))
        cpu.mem_write(0x20160,pack("<hhhh",*clip))
        cpu.mem_write(0x20180,pack("<hhhh",*op))
        cpu.mem_write(0x201a0, bytes([ch]) * 32)
        cpu.mem_write(0x201c0, pack("<H", dx or 0)*32)
        cpu.emu_start(self.start,self.stop,count=4000)
        assert cpu.reg_read(UC_X86_REG_IP) == self.stop
        assert cpu.reg_read(UC_X86_REG_SP) == sp
        for i, reg in enumerate(regs, 1):
            assert cpu.reg_read(reg) == i*0x111
        c1,c0,r1,r0,d = unpack("<5H", cpu.mem_read(0x70000+bp-12,10))
        return (d,r0,r1,c0,c1) if d == 2 else (d,)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("reference",type=Path)
    ap.add_argument("candidate",type=Path)
    ap.add_argument("--width", type=int, choices=(160,320), default=320)
    ap.add_argument("--four-color", action="store_true")
    args = ap.parse_args()
    if args.four_color and args.width != 320:
        ap.error("only the packed 320-pixel four-color mode is supported")
    screen_width = args.width
    driver = "TNDY3204.DRV" if args.four_color else ("TNDY160.DRV" if screen_width == 160 else "TANDY88.DRV")
    ref, new = Bounds(args.reference, driver=driver), Bounds(args.candidate, driver=driver)
    old_str, new_str = Bounds(args.reference, False, driver), Bounds(args.candidate, False, driver)
    rng = random.Random(8088)
    def rect():
        l,r = sorted([rng.randrange(screen_width+1),rng.randrange(screen_width+1)])
        t,b = sorted([rng.randrange(201),rng.randrange(201)])
        return l,t,r,b
    full=(0,0,screen_width,200)
    for i in range(1000):
        clip, op = rect(), rect() if i else full
        l,t = max(clip[0],op[0]), max(clip[1],op[1])
        r,b = min(clip[2],op[2]), min(clip[3],op[3])
        expected = (2,t,b,l//8,(r+7)//8) if l < r and t < b else (0,)
        assert ref(0,clip,op,opts=2) == (1,)
        for opts in (2,6):
            assert new(0,clip,op,opts=opts) == expected
        for opts in (0,4):
            assert new(0,clip,op,opts=opts) == (0,)
    assert old_str(0,full) == (1,) and new_str(0,full) == (0,)
    for x in (0,1,7,8,15,screen_width//2-9,screen_width-10,screen_width-1):
        for ch,k in ((64,1),(65,0),(66,1),(67,2),(68,1),(255,1)):
            for fixed in (0,8,20):
                width = fixed or (5,7,10)[k]
                for old, faster in ((ref,new),(old_str,new_str)):
                    assert old(1,full,x=x,ch=ch,fixed=fixed) == (2,40,49,0,screen_width//8)
                    assert faster(1,full,x=x,ch=ch,fixed=fixed) == (2,40,49,x//8,(min(x+width,screen_width)+7)//8)
    for kwargs in ({'dx':3},{'bk':2},{'opts':2,'op':full},{'opts':4,'op':full},
                   {'widths':(65535,4,4)}, {'default':250,'ch':64}, {'x':-4},
                   *({'spacing':tuple(7 if k==i else 0 for k in range(4))} for i in range(4))):
        assert new(1,full,**kwargs) == ref(1,full,**kwargs), kwargs
    for clip in ((-1,0,screen_width,200),(0,0,screen_width+1,200),(10,10,1,1)):
        assert new(0,clip,full,opts=2) == (1,)
    assert new(0,full,full,opts=8) == (1,)
    assert new(1,full,dirty=0) == (0,)
    assert new(-1,full,dirty=0) == (0,)
    if screen_width == 320 and not args.four_color:
        # The linked clip fallback must remain strictly clipped, even if the
        # font mode cannot use the detailed glyph bounds.
        assert new(5,(17,3,81,99),accel=1) == (2,3,99,2,11)
        assert new_str(5,(17,3,81,99),accel=1) == (2,3,99,2,11)
        assert new(5,(-1,3,81,99),accel=1) == (1,)
        assert new(5,(17,3,81,99),opts=8,accel=1) == (1,)
        assert new(0,(17,3,81,99),(-15,-20,41,241),opts=2) == (2,3,99,2,6)
        assert new(0,(17,3,81,99),(-42,17,-1,20),opts=2) == (0,)
        assert new(0,(17,3,81,99),(60,20,19,50),opts=2) == (1,)
    print("Linked StrBlt/ExtTextOut bounds: 4,000 zero-count clip/fill cases, 288 one-glyph cases, and fallback guards match.")


if __name__ == "__main__":
    main()
