"""Compare compiled HPXY cursor raster and old background restore to an independent oracle."""
from pathlib import Path
import argparse, random, re, struct
from unicorn import Uc, UC_ARCH_X86, UC_MODE_16, UC_HOOK_CODE
import unicorn.x86_const as R
from importlib.machinery import SourceFileLoader
pack = SourceFileLoader("hpxy_pack_check",str(Path(__file__).with_name("HPPACKCHECK.PY"))).load_module()
ne_code, address = pack.ne_code, pack.address

VGA=0xb8000
RAM=0x10000

def fixture(path):
    path=Path(path)
    listing=(path/'renderer/EGA/TCURSOR.LST').read_text(encoding='latin1')
    link=(path/'renderer/EGA/TSOFT.MAP').read_text(encoding='latin1')
    driver=(path/'HPXY.DRV').read_bytes()
    code=ne_code(driver)

    def external(name,segment):
        m=re.search(rf'^ *{segment:04X}:([A-F0-9]+)[ \t]+{name}[ \t]*$',link,re.M)
        if not m:
            raise ValueError(f'No linked symbol: {name}')
        return int(m[1],16)

    delta=external('cursor_hide',1)-address(listing,'cursor_hide proc far')
    scan=delta+address(listing,'tc_scan proc near')
    draw=delta+address(listing,'tc_draw proc near')
    erase=delta+address(listing,'tc_erase proc near')
    def data_local(name):
        match=re.search(rf'^\s*([0-9A-F]{{4}})\s+[^\n]+?\btc_{name}\s+d[wb]\s+',listing,re.M)
        if not match:
            raise ValueError(f'No cursor data symbol {name}')
        return int(match[1],16)
    orig=data_local('origin_x')
    # tcd_have loads AX from DS:tc_origin_x, a linked moffs16.
    loading=delta+address(listing,'tcd_have:')
    assert code[loading]==0xa1
    data=struct.unpack_from('<H',code,loading+1)[0]-orig
    slots={k:RAM+data+data_local(k) for k in
           ['drawn','have','origin_x','origin_y','width','height','stride','and','xor']}
    cpu=Uc(UC_ARCH_X86,UC_MODE_16)
    cpu.mem_map(0,1024*1024)
    cpu.mem_write(0,code)
    count=[0]
    cpu.hook_add(UC_HOOK_CODE,lambda *a: count.__setitem__(0,count[0]+1))

    def execute(where, df):
        for reg,v in [(R.UC_X86_REG_DS,0x1000),(R.UC_X86_REG_SS,0x7000),
                      (R.UC_X86_REG_SP,0xfe00),(R.UC_X86_REG_EFLAGS,0x202 | (0x400 if df else 0))]:
            cpu.reg_write(reg,v)
        cpu.mem_write(0x7fe00,struct.pack('<H',0xff00))
        count[0]=0
        cpu.emu_start(where,0xff00,count=60000)
        assert cpu.reg_read(R.UC_X86_REG_IP)==0xff00
        assert cpu.reg_read(R.UC_X86_REG_SP)==0xfe02
        assert cpu.reg_read(R.UC_X86_REG_DS)==0x1000
        if where==draw:
            assert bool(cpu.reg_read(R.UC_X86_REG_EFLAGS) & 0x400)==df
        return count[0]

    def sample(screen,hp,x,y,w,h,stride,and_,xor_):
        cpu.mem_write(VGA,screen)
        cpu.mem_write(RAM+external('enabled_flag',10),b'\x01')
        cpu.mem_write(RAM+external('hp_bytes',10),struct.pack('<H',hp))
        cpu.mem_write(slots['have'],b'\x01')
        cpu.mem_write(slots['drawn'],b'\x00')
        for key,value in [('origin_x',x),('origin_y',y),('width',w),('height',h),('stride',stride)]:
            cpu.mem_write(slots[key],struct.pack('<h',value))
        cpu.mem_write(slots['and'],and_)
        cpu.mem_write(slots['xor'],xor_)
        steps=execute(draw,bool(x%2))
        got=bytes(cpu.mem_read(VGA,32768))
        erase_steps=execute(erase,bool(x%2))
        assert bytes(cpu.mem_read(VGA,32768))==screen
        return got,steps+erase_steps
    return sample

def expected(screen,hp,x,y,w,h,stride,and_,xor_):
    out=bytearray(screen)
    for j in range(max(-y,0),min(200-y,h)):
        py=y+j
        for i in range(max(-x,0),min(320-x,w)):
            px=x+i
            byte=((py%4)<<13)|((hp+(py//4)*160+px//2)&8191)
            nib=4 if px%2==0 else 0
            val=(out[byte]>>nib)&15
            mask=128>>(i%8)
            s=j*stride+i//8
            if not and_[s]&mask:
                val=0
            if xor_[s]&mask:
                val^=15
            out[byte]=(out[byte]&~(15<<nib))|(val<<nib)
    return bytes(out)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('ref'); p.add_argument('opt')
    a=p.parse_args()
    baseline,optimized=fixture(a.ref),fixture(a.opt)
    rng=random.Random(8088)
    screen=rng.randbytes(32768)
    cases=0
    total=[0,0]
    for x in [-32,-31,-17,-16,-1,0,1,11,147,300,303,304,317,318,319,320]:
        for y in [-32,-31,-3,-1,0,1,151,194,195,196,198,199]:
            for pad in (0,1):
                hp=rng.choice([0,4,156,160,316,640,2236,2240,2396])
                w=rng.choice([1,7,8,15,16,17,31,32])
                h=rng.choice([1,7,16,31,32])
                stride=(w+7)//8
                if pad: stride=min(4,stride+1)
                and_=rng.randbytes(stride*h) if pad else b'\xff'*(stride*h)
                xor_=rng.randbytes(stride*h) if pad else b'\0'*(stride*h)
                shape=(screen,hp,x,y,w,h,stride,and_,xor_)
                witness=expected(*shape)
                for n,test in enumerate((baseline,optimized)):
                    actual,steps=test(*shape)
                    assert actual==witness,(n,hp,x,y,w,h,stride,
                             next(i for i,(aa,bb) in enumerate(zip(actual,witness)) if aa!=bb))
                    total[n]+=steps
                cases+=1
    # Force 8KiB wrap and exact-end cases rather than rely on random starts.
    for y in (176,177,178,179,192,193,194,195,196,197,198,199):
        for x in (16,17,24,25):
            for remaining in (4,8):
                hp=8192-remaining-(y//4)*160-(x//2)
                assert 0<=hp<=2400 and hp%4==0
                w,h,stride=16,1,2
                shape=(screen,hp,x,y,w,h,stride,b"\xaa\xaa",b"\xcc\xcc")
                witness=expected(*shape)
                for n,test in enumerate((baseline,optimized)):
                    actual,steps=test(*shape)
                    assert actual==witness,(n,hp,x,y,w)
                    total[n]+=steps
                cases+=1
    print(f"{cases} compiled HPXY cursor draw/erase oracle matches; instruction totals {total}.")
if __name__=='__main__': main()
