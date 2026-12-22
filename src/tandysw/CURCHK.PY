#!/usr/bin/env python3
"""Check fixed-mode cursor exports from linked NE binaries with Unicorn."""
from pathlib import Path
import argparse
import random
import re
from struct import unpack_from, pack, pack_into
from unicorn import Uc, UC_ARCH_X86, UC_MODE_16, UC_HOOK_CODE
from unicorn.x86_const import (
    UC_X86_REG_AX, UC_X86_REG_BP, UC_X86_REG_BX, UC_X86_REG_CS,
    UC_X86_REG_CX, UC_X86_REG_DI, UC_X86_REG_DS, UC_X86_REG_DX,
    UC_X86_REG_EFLAGS, UC_X86_REG_ES, UC_X86_REG_IP, UC_X86_REG_SI,
    UC_X86_REG_SP, UC_X86_REG_SS,
)

VIDEO = 0xb8000
DATA = 0x3000
SHAPE = 0x4000
STACK = 0x7000
SP = 0xff00
STOP = 0xff80
SCREEN = 0x8000
VIDEO_GUARD = b'\x68\xb3' * (SCREEN // 2)

def load_driver(path, width, four_color=False):
    if width == 640:
        filename = 'TNDY6404.DRV' if four_color else 'TNDY6402.DRV'
    elif four_color:
        filename = 'TNDY3204.DRV'
    else:
        filename = 'TNDY160.DRV' if width == 160 else 'TANDY88.DRV'
    raw = (path / filename).read_bytes()
    (ne,) = unpack_from('<I', raw, 0x3c)
    assert raw[ne:ne+2] == b'NE'
    (nseg,) = unpack_from('<H', raw, ne+0x1c)
    (table,) = unpack_from('<H', raw, ne+0x22)
    (align,) = unpack_from('<H', raw, ne+0x32)
    seg = {i: i*0x1000 for i in range(2, nseg+1)}
    seg.update({1: 0, 10: DATA, 3: 0x1000, 4: 0x2000,
                11: 0x5000, 5: 0x6000, 6: 0xa000, 7: 0xc000,
                8: 0xd000, 9: 0xe000, 2: 0xf000})
    def record(i):
        return unpack_from('<4H', raw, ne+table+(i-1)*8)
    body = {}
    for i in (1,10):
        sec, size, flags, minimum = record(i)
        start = sec << align
        data = bytearray(raw[start:start+size])
        if flags & 0x100:
            (count,) = unpack_from('<H',raw,start+size)
            for j in range(count):
                typ, mode, source, target, off = unpack_from('<2B3H',raw,start+size+2+j*8)
                if mode != 0 or target not in seg:
                    continue
                assert typ in (2,3,5), (typ,mode)
                seen = set()
                while source != 0xffff:
                    assert source not in seen
                    seen.add(source)
                    (link,) = unpack_from('<H',data,source)
                    if typ == 2:
                        pack_into('<H',data,source,seg[target])
                    elif typ == 3:
                        pack_into('<HH',data,source,off,seg[target])
                    else:
                        pack_into('<H',data,source,off)
                    source = link
        body[i] = bytes(data).ljust(minimum, b'\0')
    symbols = {}
    mp = (path / 'renderer/EGA/TSOFT.MAP').read_text(encoding='latin1')
    for s in ('SetCursor','MoveCursor','CheckCursor','cursor_hide','cursor_show',
              'cursor_begin_retain','cursor_end_retain','enabled_flag'):
        m = re.search(r'^ ([0-9A-F]{4}):([0-9A-F]{4}) +'+s+r'(?=\s)', mp, re.M)
        assert m, s
        symbols[s] = tuple(int(x,16) for x in m.groups())
    return body, symbols

class Driver:
    def __init__(self, path, width, four_color=False):
        self.width = width
        self.planar_pair = width == 640 and four_color
        self.banks = 4 if self.planar_pair or (width == 320 and not four_color) else 2
        self.pixels_per_byte = 8 if width == 640 else (4 if four_color else 2)
        self.bytes_per_group = 2 if self.planar_pair else 1
        self.body, self.symbols = load_driver(path,width,four_color)
        self.cpu = Uc(UC_ARCH_X86, UC_MODE_16)
        self.cpu.mem_map(0,1024*1024)
        self.cpu.mem_write(0,self.body[1])
        self.n = 0
        self.cpu.hook_add(UC_HOOK_CODE,self.step)

    def step(self,*_):
        self.n += 1

    def start(self,screen):
        self.cpu.mem_write(DATA<<4,self.body[10])
        sec,off = self.symbols['enabled_flag']
        assert sec==10
        self.cpu.mem_write((DATA<<4)+off,b'\1')
        self.cpu.mem_write(VIDEO,screen)
        # ES=B800h. Verify the upper half of its addressable range is never
        # modified, including wrapped-negative offsets at the screen edges.
        self.cpu.mem_write(VIDEO+SCREEN,VIDEO_GUARD)

    def visible(self):
        assert self.cpu.mem_read(VIDEO+SCREEN,SCREEN)==VIDEO_GUARD
        return bytes(self.cpu.mem_read(VIDEO,SCREEN))

    def call(self,name,*args,regs=None):
        sec,start=self.symbols[name]
        assert sec==1
        frame=pack('<'+'H'*(len(args)+2), STOP,0,*(a&65535 for a in args))
        self.cpu.mem_write((STACK<<4)+SP,frame)
        preserve = {UC_X86_REG_BP: 0xe1, UC_X86_REG_DS: DATA,
                    UC_X86_REG_SI: 0xa123, UC_X86_REG_DI: 0xb234}
        if name in {'cursor_hide', 'cursor_show'}:
            preserve.update({UC_X86_REG_AX: 0x1234, UC_X86_REG_BX: 0x2345,
                             UC_X86_REG_CX: 0x3456, UC_X86_REG_DX: 0x4567,
                             UC_X86_REG_ES: SHAPE, UC_X86_REG_EFLAGS: 0x602})
        if regs:
            preserve.update(regs)
        for reg,v in ((UC_X86_REG_CS,0),(UC_X86_REG_DS,DATA),
                      (UC_X86_REG_ES,SHAPE),(UC_X86_REG_SS,STACK),
                      (UC_X86_REG_SP,SP),(UC_X86_REG_BP,0xe1),
                      (UC_X86_REG_EFLAGS,0x202)):
            self.cpu.reg_write(reg,v)
        for reg,v in preserve.items():
            self.cpu.reg_write(reg,v)
        self.n=0
        self.cpu.emu_start(start,STOP,count=100000)
        assert self.cpu.reg_read(UC_X86_REG_IP)==STOP,name
        assert self.cpu.reg_read(UC_X86_REG_SP)==SP+len(frame),name
        for reg,v in preserve.items():
            assert self.cpu.reg_read(reg)==v,(name,reg)
        return self.n, self.cpu.reg_read(UC_X86_REG_AX)

    def video_offset(self,y,x):
        return (y%self.banks)*8192+(y//self.banks)*(self.width//self.pixels_per_byte*self.bytes_per_group)+x

    def shape(self,w,h,hx,hy,stride,aa,xx):
        self.cpu.mem_write((SHAPE<<4)+0x200,
                           pack('<6H',hx,hy,w,h,stride,0)+aa+xx)
        assert self.call('SetCursor',0x200,SHAPE)[1]==1

def oracle(driver, bg, w,h,hx,hy,stride, aa,xx, x,y):
    v=bytearray(bg)
    for dy in range(h):
        sy=y-hy+dy
        if not 0<=sy<200: continue
        for dx in range(w):
            sx=x-hx+dx
            if not 0<=sx<driver.width: continue
            mask=0x80>>(dx%8)
            pos=dy*stride+dx//8
            ppb=driver.pixels_per_byte
            byte=driver.video_offset(sy,(sx//ppb)*driver.bytes_per_group)
            bits=8//ppb
            pixmask=((1<<bits)-1)<<(bits*(ppb-1-sx%ppb))
            for dst in range(byte,byte+driver.bytes_per_group):
                if not aa[pos]&mask:
                    v[dst]&=255^pixmask
                if xx[pos]&mask:
                    v[dst]^=pixmask
    return bytes(v)

def validate(driver,case,bg,positions):
    w,h,hx,hy,stride,aa,xx=case
    driver.start(bg)
    driver.shape(*case)
    assert driver.visible()==oracle(driver,bg,*case,driver.width//2,100),('initial',case[:5])
    counts=[]
    for x,y in positions:
        c,rv=driver.call('MoveCursor',y,x)
        assert rv==1
        counts.append(c)
        assert driver.visible()==oracle(driver,bg,*case,x,y),('move',case[:5],x,y)
    driver.call('cursor_hide')
    assert driver.visible()==bg,('erase',case[:5])
    driver.call('cursor_hide')
    driver.call('MoveCursor',99,101)
    driver.call('cursor_show')
    assert driver.visible()==bg,('nested show',case[:5])
    driver.call('cursor_show')
    assert driver.visible()==oracle(driver,bg,*case,101,99),('defer',case[:5])
    assert driver.call('SetCursor',0,0)[1]==1
    assert driver.visible()==bg,('remove',case[:5])
    # The invalid-shape path must keep its return ABI and leave the original
    # background intact. It must not accidentally use the last packed masks.
    driver.cpu.mem_write((SHAPE<<4)+0x200,pack('<6H',0,0,33,4,4,0))
    assert driver.call('SetCursor',0x200,SHAPE)[1]==0
    driver.call('MoveCursor',100,100)
    assert driver.visible()==bg,('reject-width',case[:5])
    return counts

def flush_paths(driver,bg,case):
    # Test the exact bounded-write lease already used from the TSOFT
    # renderer, in addition to its simpler hide/show entry points.
    token = (STACK << 4) + 0x100
    preserve_si = {UC_X86_REG_SI: 0x100}
    for y,x,expected in ((10,5,1),(100,driver.width*driver.bytes_per_group//(2*driver.pixels_per_byte),0)):
        driver.start(bg)
        driver.shape(*case)
        driver.cpu.mem_write(token,b'\xff\xff')
        args = {UC_X86_REG_AX:y,UC_X86_REG_BX:y+1,
                UC_X86_REG_CX:x,UC_X86_REG_DX:x+1, **preserve_si}
        driver.call('cursor_begin_retain',regs=args)
        assert driver.cpu.mem_read(token,2)==pack('<H',expected)
        assert driver.visible()==(oracle(driver,bg,*case,driver.width//2,100) if expected else bg)
        new_bg=bytearray(bg)
        offset=driver.video_offset(y,x)
        new_bg[offset]^=0xff
        driver.cpu.mem_write(VIDEO+offset,bytes(new_bg[offset:offset+1]))
        driver.call('MoveCursor',99,101)
        driver.call('cursor_end_retain',regs=preserve_si)
        assert driver.cpu.mem_read(token,2)==b'\2\0'
        assert driver.visible()==oracle(driver,new_bg,*case,101,99)
        driver.call('cursor_hide')
        assert driver.visible()==new_bg

def replace_active_shape(driver,bg,first):
    second = (3,4,2,1,4,bytes([0x00])*16,bytes([0xff])*16)
    driver.start(bg)
    driver.shape(*first)
    driver.call('MoveCursor',198,driver.width-2)
    driver.shape(*second)
    assert driver.visible()==oracle(driver,bg,*second,driver.width-2,198)
    driver.call('MoveCursor',1,1)
    assert driver.visible()==oracle(driver,bg,*second,1,1)
    assert driver.call('SetCursor',0,0)[1]==1
    assert driver.visible()==bg

def load_cursor(path):
    # The build's stock .CUR files are 1-bit, single-image Windows cursor
    # resources: a DIB header, two palette colors, XOR then AND. DIB rows
    # are bottom-up; Win16 display SetCursor takes top-down AND then XOR.
    raw = path.read_bytes()
    assert unpack_from('<3H',raw) == (0,2,1)
    w,h,_,_,hx,hy,length,offset = unpack_from('<4B2H2I',raw,6)
    assert offset+length == len(raw)
    assert unpack_from('<3I2H',raw,offset) == (40,w,2*h,1,1)
    stride = ((w+31)//32)*4
    base = offset+48
    def rows(plane):
        begin = base + plane*stride*h
        return b''.join(raw[begin+y*stride:begin+(y+1)*stride]
                        for y in range(h-1,-1,-1))
    assert base + 2*stride*h == len(raw)
    return w,h,hx,hy,stride,rows(1),rows(0)


def exercise(reference,candidate,width=320,four_color=False):
    old=Driver(reference,width,four_color)
    new=Driver(candidate,width,four_color)
    rng=random.Random(8088)
    randbytes=lambda n: bytes(rng.randrange(256) for _ in range(n))
    bg=randbytes(SCREEN)
    cases=[]
    for w in range(1,33):
        for h in (1, 16, 32):
            s=rng.randint((w+7)//8,4)
            hx=rng.randrange(w)
            hy=rng.randrange(h)
            cases.append((w,h,hx,hy,s,randbytes(h*s),randbytes(h*s)))
    for fill in [(255,0),(0,0),(255,255),(0,255)]:
        w=h=32
        cases.append((w,h,31,31,4,bytes([fill[0]])*128,bytes([fill[1]])*128))
    stock = ['NORMAL','IBEAM','WAIT']
    for name in stock:
        path = reference / 'resources' / (name + '.CUR')
        cases.append(load_cursor(path))
    counts=[]
    for case in cases:
        hx,hy=case[2:4]
        pos=[(width//2-10,90),(width//2-9,91), (hx,hy),(hx-1,hy-1), (hx-12,hy-9),
             (width-1,199),(width-2,198),(width,199),(width+30,220),(-1,-1), (101,99)]
        counts.append((validate(old,case,bg,pos),validate(new,case,bg,pos)))
    flush_paths(old,bg,cases[-4])
    flush_paths(new,bg,cases[-4])
    replace_active_shape(old,bg,cases[-4])
    replace_active_shape(new,bg,cases[-4])
    print(len(cases),'masks x',len(pos),'moves: exact framebuffer, erase, nested/deferred cursor checks')
    print('Renderer write leases and active shape replacement preserved the background.')
    print('32x32 opaque fully-visible even/odd MoveCursor instructions:',
          counts[-4][0][:2], '->',counts[-4][1][:2])
    for name,(a,b) in zip(stock,counts[-3:]):
        print(name, 'stock Windows cursor:',a[:2],'->',b[:2])
    print('Counts are not timings; no Windows session or Tandy scanout simulated.')

if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('reference',type=Path)
    ap.add_argument('candidate',type=Path)
    ap.add_argument("--width",type=int,choices=(160,320,640),default=320)
    ap.add_argument("--four-color",action="store_true")
    a=ap.parse_args()
    if a.four_color and a.width == 160:
        ap.error("no four-color profile at 160 pixels")
    exercise(a.reference,a.candidate,a.width,a.four_color)
