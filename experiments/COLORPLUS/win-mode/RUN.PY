"""Qualify the isolated stock Win3 ColorPlus mixed mode and optional native footage."""
import argparse,fcntl,json,os,pty,re,select,shutil,struct,subprocess as sp,time,zlib
from importlib.machinery import SourceFileLoader
from pathlib import Path

HERE=Path(__file__).resolve().parent
TX=SourceFileLoader('mode_run',str(HERE.parent/'win-txn/RUN.PY')).load_module()
WIT=TX.base
PIX_NARROW=[0,8,1,9,2,10,3,11,4,12,5,13,6,14,7,15]
PIX_WIDE=[0,0,1,1,2,2,3,3,0,3,1,1,2,2,3,3]
MARK_SEP='='

def stage(a):
    a.expected=7
    m=TX.stage(a)
    for name,dst,add in [
        ('WIN.INI','::WINDOWS/WIN.INI',f'\r\n\r\n[ColorPlus mode trial]\r\nFixed={int(a.width==320)}\r\n'),
        ('CPGATE.INI','::CPGATE.INI',f'Cold={int(not a.live)}\r\nCapture={int(bool(a.tap))}\r\n')]:
        p=a.out/name
        p.write_bytes(p.read_bytes()+add.encode('ascii'))
        m('mcopy','-o',p,dst)
    assert m('mtype','::WINDOWS/SYSTEM/CPPANG.DRV')==(a.build/'CPPANG.DRV').read_bytes()
    return m

def pixel(data,w,x,y):
    base=(0x2000 if y&1 else 0)+(y//2)*80
    if w==640:
        i=base+x//8;s=7-(x%8)
        return ((data[i]>>s)&1)|(((data[i+0x4000]>>s)&1)<<1)
    i=base+x//4;s=6-2*(x%4)
    return ((data[i]>>s)&3)|(((data[i+0x4000]>>s)&3)<<2)

def verify(out,w,live):
    s=(out/'CPGATE.LOG').read_text().splitlines()
    tests=[x for x in s if not x.startswith('OBS ')]
    head='IDENTITY OWNED STOCK WRONG_MODE_REFUSED EDIT EQUAL_APP_CLIP_REFUSED SAVED_DC_REFUSED SAVED_DC_KEPT CUSTOM_CURSOR_REFUSED BASE_WITNESS BASE_RAW'
    if live:head+=' MIXED_TARGET TARGET_REPAINT TARGET_WITNESS TARGET_RAW SOURCE_REPAINT RETURN_SOURCE ROUNDTRIP FORCED_TARGET FORCED_TARGET_REPAINT FORCED_WITNESS FORCED_POSTCHECK_REJECT FORCED_SOURCE_REPAINT ROLLBACK FORCED_ROLLBACK'
    head+=' AFTER_RAW FINISHED PASS'
    assert tests==[x+'=1' for x in head.split()],'\n'.join(s)
    assert f'OBS WIDTH={w}' in s and not any(x.startswith('OBS USER_FAIL=') for x in s),s
    assert (out/'DOS.OK').read_text().strip()=='EXITED'
    before=(out/'CPBEFORE.BIN').read_bytes()
    after=(out/'CPAFTER.BIN').read_bytes()
    assert len(before)==len(after)==32768
    if live:
        # Desktop/window invalidation can change pixels outside the oracle
        # after geometry. The entire independent swatch bands must still
        # deterministically return from the same stock rendering.
        for y in range(142,161):
            for x in range(16,304):
                assert pixel(after,w,x,y)==pixel(before,w,x,y),(x,y)
        target=(out/'CPWIDE.BIN').read_bytes()
        assert len(target)==32768
    else:
        assert before==after
        target=None
    for ww,image in [(w,before),(w,after)]+([(960-w,target)] if live else []):
        expect=PIX_NARROW if ww==320 else PIX_WIDE
        assert [pixel(image,ww,20+i*18,151) for i in range(16)]==expect
        assert pixel(image,ww,ww-2,198)==(5 if ww==320 else 1)
        assert pixel(image,ww,ww-1,199)==(6 if ww==320 else 2)
    print('ColorPlus',w,'PASS:',len(tests),'checks with exact hardware plane packing and DOS exit.',flush=True)

def ingest(a,marks):
    path=a.out/'fresh.xtcap'
    native=[]
    with path.open('rb') as f:
        assert f.read(8)==b'XTCAP1LE'
        while True:
            s,w,h,raw,n=struct.unpack('<QHHII',f.read(20))
            if (w,h)==(0,0):
                assert raw==len(native) and n==0 and not f.read(1)
                break
            assert n>0 and raw==4*w*h
            packed=f.read(n)
            assert len(packed)==n
            body=zlib.decompress(packed)
            assert len(body)==raw
            if native:assert s>native[-1][0]
            native.append((s,w,h,packed))
    assert len(marks)==6 and [k for _,k in marks]==[
        f'BEGIN={a.width}',f'REQUEST={960-a.width}',f'SETTLED={960-a.width}',
        f'REQUEST={a.width}',f'SETTLED={a.width}',f'END={a.width}'],marks
    end=marks[-1][0]
    lo=native[0][0]
    assert lo<=marks[1][0]<end and 6e9<end-lo<100e9
    phases=[]
    counts=[]
    for i in (0,2,4):
        w=int(marks[i][1].split('=')[1])
        edge=marks[i+1][0]
        upto=[e for e in native if e[0]<edge]
        assert upto
        _,rx,ry,p=upto[-1]
        assert 640<=rx<=704 and 200<=ry<=432,(rx,ry)
        # Native 86Box's crop can add margin/correct aspect, but the
        # exact swatch band has more unique hues in 16-color mode.
        px=zlib.decompress(p)
        target=16 if w==320 else 4
        best=None
        for x0 in range(0,33,2):
          for y in range(int(ry*.72),int(ry*.79)):
            row=[tuple(px[(y*rx+x0+int(q*rx/640))*4:(y*rx+x0+int(q*rx/640))*4+3])
                 for q in (40+36*k if w==320 else 20+18*k for k in range(16))]
            unique=len(set(row))
            if unique==target and (w!=320 or row[0]!=row[-1]):
                best=(x0,y,unique);break
          if best:break
        assert best,(w,rx,ry)
        counts.append([w,*best])
    words={320:'320 × 200 • 16 colors',640:'640 × 200 • 4 colors'}
    for at,tag in marks[:-1]:
        key,next_width=tag.split(MARK_SEP)
        purpose={'BEGIN':'steady','REQUEST':'request','SETTLED':'settled'}[key]
        phases.append({'at_ns':max(at,lo),'kind':purpose,
                       'label':('Request ' if purpose=='request' else '')+words[int(next_width)]})
    assert all(x['at_ns']<y['at_ns'] for x,y in zip(phases,phases[1:]))
    shot={'adapter':'Plantronics ColorPlus','part':'live switch','model':'86Box Plantronics ColorPlus model',
        'app':'Same Windows 3.0 test Edit control; all 16 backing inks survive','route':'owned lab',
        'verified_path':'Isolated single-task driver/controller; held DC, refused clips, and forced rollback checked',
        'arrival_semantics':'Guest log receipt on host monotonic clock; authentic presented frames',
        'sampling':'present-event','verified':True,'trim':[lo,end],
        'source':{'format':'xtcap','path':str(path)},
        'phases':phases,'scale':'raw-integer'}
    (a.out/'SHOT.JSON').write_text(json.dumps(shot,indent=2)+'\n')
    print((end-lo)/1e9,'sec, color evidence',counts,flush=True)

def run(a):
    assert shutil.disk_usage(a.out.parent).free>=1024**3
    if a.live:
        assert 'C4059' not in (a.build/'witness/BUILD.LOG').read_text(), 'refuse a controller that lost a segment'
        p=Path(a.qualified)
        for ww in (320,640):
            receipt=p/str(ww)
            verify(receipt,ww,False)
            img=str(receipt/'disk.img')+'@@8704'
            for guest,source in [('::WINDOWS/SYSTEM/CPPANG.DRV',a.build/'CPPANG.DRV'),
                                 ('::CPGATE.EXE',a.build/'witness/CPGATE.EXE')]:
                assert sp.check_output(['mtype','-i',img,guest])==source.read_bytes(),(ww,guest)
    with a.lease.open('r+b') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX)
        m=stage(a)
        img=a.out/'disk.img'
        host=(a.out/'host.log').open('wb')
        env=dict(os.environ)
        arm=a.out/'arm.capture'
        if a.tap:env.update(LD_PRELOAD=str(a.tap),XT_CAPTURE_ARM=str(arm),XT_CAPTURE_PATH=str(a.out/'fresh.xtcap'))
        master,slave=pty.openpty()
        proc=sp.Popen([a.box,'-N','-P',a.out,'-R',a.roms,'-L',a.out/'emu.log',a.out/'machine.cfg'],
            stdin=slave,stdout=slave,stderr=host,start_new_session=True,env=env)
        os.close(slave)
        t=time.monotonic();fast=False;marks=[];records=[];done=False
        try:
            with (a.out/'console.log').open('wb') as console:
                while proc.poll() is None and time.monotonic()-t<185:
                    if select.select([master],[],[],.020 if a.tap else .25)[0]:
                        try:console.write(os.read(master,4096));console.flush()
                        except OSError:break
                    if not fast and not arm.exists() and time.monotonic()-t>1:
                        os.write(master,b'fastfwd\n');fast=True
                    if a.tap:
                        old=records;records=[]
                        for item in m('mtype','::VIDMARK.LOG',check=False).split(b'\r\n')[:-1]:
                            if any(c<32 or c>126 for c in item):break
                            records.append(item)
                        if records[:len(old)]!=old:records=old
                        for event in records[len(old):]:
                            e=event.decode('ascii')
                            if e.startswith('BEGIN='):
                                arm.touch(mode=0o600,exist_ok=False)
                                if fast:os.write(master,b'fastfwd\n');fast=False
                            marks.append([time.monotonic_ns(),e])
                    done=m('mtype','::DOS.OK',check=False).strip()==b'EXITED'
                    if done:break
            os.write(master,b'exit\n');proc.wait(timeout=8)
        finally:
            if proc.poll() is None:
                proc.terminate()
                try:proc.wait(timeout=5)
                except sp.TimeoutExpired:proc.kill();proc.wait()
            os.close(master);host.close()
            for f in ('DOS.OK','CPGATE.LOG','CPBEFORE.BIN','CPAFTER.BIN','CPWIDE.BIN','START.TXT','VIDMARK.LOG'):
                (a.out/f).write_bytes(m('mtype','::'+f,check=False))
            if a.tap:(a.out/'EVENTS.JSON').write_text(json.dumps(marks,indent=2)+'\n')
        assert proc.returncode==0 and done,(proc.returncode,done)
    verify(a.out,a.width,a.live)
    if a.tap:ingest(a,marks)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('repo','box','roms','config','lease','windows','shell','tsui','seed','build','out'):
        p.add_argument('--'+n,type=lambda s:Path(s).resolve(),required=True)
    p.add_argument('--width',type=int,choices=(320,640),required=True)
    p.add_argument('--qualified',type=lambda s:Path(s).resolve())
    p.add_argument('--live',action='store_true')
    p.add_argument('--tap',type=lambda s:Path(s).resolve())
    a=p.parse_args()
    if (a.tap or a.qualified) and not a.live or a.live and not a.qualified:
        p.error('Mutation attempts require verified prior cold qualification')
    run(a)
