"""8086 execution vs independent RGB quantizer, including surface preservation."""
from pathlib import Path
from tempfile import TemporaryDirectory
import random,sys,struct,subprocess
from unicorn import Uc,UC_ARCH_X86,UC_MODE_16
from unicorn import x86_const as X
D=Path(__file__).resolve().parent
def verify(binary):
    em=Uc(UC_ARCH_X86,UC_MODE_16);em.mem_map(0,0x100000)
    target,stop=struct.unpack_from('<HH',binary)
    cs,ds,es,ss=0x1000,0x3000,0x5000,0x6000;em.mem_write(cs<<4|0x100,binary)
    rng=random.Random(0x1512); visible={(0,0,0):0,(0,255,255):1,(255,0,255):2,(255,255,255):3}
    rgb=[(0,0,0),(128,0,0),(0,128,0),(128,128,0),(0,0,128),(128,0,128),(0,128,128),(128,128,128),(64,64,64),(255,0,0),(0,255,0),(255,255,0),(0,0,255),(255,0,255),(0,255,255),(255,255,255)]
    def ix(k):return min(visible.items(),key=lambda p:sum((a-b)**2 for a,b in zip(rgb[k],p[0])))[1]
    atlas=rng.randbytes(64000);em.mem_write(ds<<4,atlas);guards=bytes([0x9d])*0x4200
    def call(y,x,n):
        for key,v in dict(CS=cs,DS=ds,ES=es,SS=ss,SP=0xfe00,SI=y*320,DI=0x100+((y&1)*8192)+(y//2)*80,BX=x,CX=n).items():
            em.reg_write(getattr(X,'UC_X86_REG_'+key),v)
        em.mem_write((ss<<4)+0xfe00,struct.pack('<H',stop))
        em.emu_start((cs<<4)+target,(cs<<4)+stop,count=90000)
        assert em.reg_read(X.UC_X86_REG_IP)==stop
        return em.reg_read(X.UC_X86_REG_EFLAGS)&1
    legacy16=set();narrow=set()
    for j in range(3):
        em.mem_write(es<<4,guards);expected=bytearray(guards)
        for y in range(200):
            split=rng.randrange(1,40);assert call(y,0,split)==0 and call(y,split,65535)==0
            assert call(y,40,80)==1 and call(y,0,0)==0
            for x in range(0,320,4):
                out=0
                for xx in range(x,x+4):
                    k=sum(1<<pi for pi in range(4) if atlas[y*320+pi*80+xx//8]&(128>>(xx&7)))
                    val=ix(k);legacy16.add(k);narrow.add(val);out=(out<<2)|val
                expected[0x100+(y&1)*8192+y//2*80+x//4]=out
        assert em.mem_read(es<<4,len(guards))==expected
        assert em.mem_read(ds<<4,len(atlas))==atlas
    assert (len(legacy16),len(narrow))==(16,4)
    print('PC1512 projection: all 16 old source values, 192000 displayed pixels, immutable 64000-byte backing and whole destination guard passed.')
if __name__=='__main__':
    with TemporaryDirectory() as tmp:
        t=Path(tmp);src='.8086\ncode segment para public "CODE"\nassume cs:code\norg 100h\ndw offset p15_project4,offset done\ndone: hlt\n'+(D/'PROJECT.INC').read_text()+'\ncode ends\nend\n'
        (t/'q.asm').write_text(src);subprocess.run([str(Path(sys.argv[1]).resolve()),'-q','-bin','-Foq.com','q.asm'],cwd=t,check=True);verify((t/'q.com').read_bytes())
