"""Test the modeled Olivetti PC1 B000 projector in disposable 8088 DOS.

Supply a private 86Box binary with the neighboring MODEL.PY aperture
adaptation and observational mode tracing. A stock B800 emulator is not
a substitute. No disk image, ROM, Windows media or driver binary is saved
in the source bundle.
"""
import argparse
import fcntl
import os
from pathlib import Path
import pty
import re
import select
import shutil
import struct
import subprocess as sp
import time
from PIL import Image

ORIGINS=((0,0),(7,13),(160,40),(0,0))
FILES=tuple(f'PAN{i}.BIN' for i in range(4))
EXTRA=('PANBAD.BIN','CANCHK.BIN','TEXT0.BIN','TEXT1.BIN','P1RES.BIN','RUN.OK')
RGB3=((0,0,0),(0,0,5),(0,5,0),(0,5,5),(5,0,0),(5,0,5),(5,2,0),(5,5,5),
      (2,2,2),(2,2,7),(2,7,2),(2,7,7),(7,2,2),(7,2,7),(7,7,2),(7,7,7))
RGB=tuple(bytes(v*255//7 for v in c) for c in RGB3)

def ink(x,y):
    return ((x*3+y*5)^((x//11)*7)^((y//7)*13)^((x*y)//103)) & 15

def canvas():
    out=bytearray()
    for y in range(240):
        for p in range(4):
            for cell in range(40):
                out.append(sum(((ink(8*cell+i,y)>>p)&1)<<(7-i) for i in range(8)))
    return out

def expected(ox,oy):
    vram=bytearray(b'\x7d\xc3'*8192)
    for y in range(200):
        base=(y%2)*8192+(y//2)*80
        for cell in range(80):
            x=ox+2*cell
            vram[base+cell]=(ink(x,oy+y)<<4)|ink(x+1,oy+y)
    frame=b''.join(RGB[ink(ox+x,oy+y)]*4 for y in range(200) for x in range(160))
    return bytes(vram),frame

def verify(out):
    assert (out/'RUN.OK').read_bytes().strip()==b'RETURNED'
    mode=re.findall(r'mode 03d([89])=([0-9a-f]{2})',(out/'host.log').read_text(errors='replace').lower())
    paired=[(v,c) for ((p,v),(q,c)) in zip(mode,mode[1:]) if p=='8' and q=='9' and v=='4a']
    assert paired==[('4a','00')] and [v for p,v in mode if p=='8'][-1] in ('29','09'),mode
    for i,(x,y) in enumerate(ORIGINS):
        got=(out/FILES[i]).read_bytes()
        vram,frame=expected(x,y)
        assert got==vram, (i,'first differing aperture offset',
                           next((k for k,(a,b) in enumerate(zip(got,vram)) if a!=b),None),len(got))
        with Image.open(out/f'FRAME{i}.PNG') as im:
            assert im.size==(640,200),(i,im.size)
            raw=im.convert('RGB').tobytes()
            assert raw==frame,(i,'first differing raster pixel',
                next((k//3 for k,(a,b) in enumerate(zip(raw,frame)) if a!=b),None))
    assert (out/'PAN2.BIN').read_bytes()==(out/'PANBAD.BIN').read_bytes()
    assert (out/'PAN0.BIN').read_bytes()==(out/'PAN3.BIN').read_bytes()
    assert (out/'CANCHK.BIN').read_bytes()==bytes(canvas())
    prior,after=((out/n).read_bytes() for n in ('TEXT0.BIN','TEXT1.BIN'))
    assert len(prior)==16384 and prior==after
    data=(out/'P1RES.BIN').read_bytes()
    m,w,s,c,m2,w2,s2,c2=struct.unpack('<BBHHBBHH',data[4:])
    assert data[:4]==b'P1P1' and (m,w,s,c)==(m2,w2,s2,c2) and (m,w)==(3,80) and s
    print('PC1 model: four exact 16 KiB captures and 128,000 logical pixels; 16 scanout colors; DOS restored.',flush=True)

def run(a):
    a.out.mkdir()
    image=a.out/'disk.img'
    shutil.copyfile(a.seed,image)
    def m(prog,*args):
        return sp.run([prog,'-i',str(image)+'@@8704',*map(str,args)],stdout=sp.PIPE,
                      stderr=sp.PIPE,check=prog!='mtype').stdout
    bat=('@echo off\r\nP1TEST.COM\r\nif errorlevel 1 goto BAD\r\n'
        'echo RETURNED>RUN.OK\r\ngoto DONE\r\n:BAD\r\necho FAIL>RUN.OK\r\n:DONE\r\n')
    (a.out/'AUTOEXEC.BAT').write_bytes(bat.encode('ascii'))
    (a.out/'CANVAS.BIN').write_bytes(canvas())
    m('mcopy',a.out/'AUTOEXEC.BAT',a.out/'CANVAS.BIN',a.probe,'::')
    cfg=a.config.read_text()
    for name,value in (('gfxcard','v6355d'),('cpu_family','8088'),('cpu_speed','4772728'),('display_type','2')):
        cfg,n=re.subn(r'^'+name+r'\s*=.*$',name+' = '+value,cfg,flags=re.M)
        assert n==1,name
    (a.out/'machine.cfg').write_text(cfg)
    with a.lease.open('r+b') as lease,(a.out/'host.log').open('wb') as host:
        fcntl.flock(lease,fcntl.LOCK_EX)
        master,slave=pty.openpty()
        proc=sp.Popen([a.box,'-N','-P',a.out,'-R',a.roms,'-L',a.out/'emu.log',a.out/'machine.cfg'],
                     stdin=slave,stdout=slave,stderr=host,start_new_session=True)
        os.close(slave)
        start=time.monotonic()
        shots=0
        mark=b''
        try:
            with (a.out/'console.log').open('wb') as con:
                while proc.poll() is None and time.monotonic()-start<150:
                    if select.select([master],[],[],.06)[0]:
                        try:con.write(os.read(master,4096));con.flush()
                        except OSError:break
                    if shots<len(FILES) and len(m('mtype','::'+FILES[shots]))==16384:
                        time.sleep(.16)
                        pending=set((a.out/'screenshots').glob('*.png'))
                        os.write(master,b'screenshot\n')
                        for _ in range(20):
                            fresh=set((a.out/'screenshots').glob('*.png'))-pending
                            if len(fresh)==1:
                                p=fresh.pop()
                                if p.read_bytes().endswith(b'IEND\xaeB`\x82'):
                                    shutil.copyfile(p,a.out/f'FRAME{shots}.PNG')
                                    break
                            time.sleep(.04)
                        else:raise RuntimeError(f'screenshot stage {shots} did not finish')
                        shots+=1
                    mark=m('mtype','::RUN.OK').strip()
                    if mark:break
                os.write(master,b'exit\n')
                proc.wait(timeout=8)
        finally:
            if proc.poll() is None:
                proc.terminate()
                try:proc.wait(timeout=5)
                except sp.TimeoutExpired:proc.kill();proc.wait()
            os.close(master)
            for name in FILES+EXTRA:
                (a.out/name).write_bytes(m('mtype','::'+name))
    assert (proc.returncode,shots,mark)==(0,4,b'RETURNED'),(proc.returncode,shots,mark)
    verify(a.out)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('box','roms','config','lease','seed','probe','out'):
        p.add_argument('--'+n,type=lambda s:Path(s).resolve(),required=True)
    run(p.parse_args())
