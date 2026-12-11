"""Stage and check the CPPAN preflight in an isolated real-mode Win3 guest."""
import argparse
import fcntl
from importlib.machinery import SourceFileLoader
import os
from pathlib import Path
import pty
import re
import select
import shutil
import subprocess as sp
import time
from zipfile import ZipFile

def stage(a):
    a.out.mkdir()
    img=a.out/'disk.img'
    shutil.copyfile(a.seed,img)
    def m(exe,*args,check=True):
        return sp.run([exe,'-i',str(img)+'@@8704',*map(str,args)],
                      stdout=sp.PIPE,stderr=sp.PIPE,check=check).stdout
    def copy(where,*sources):
        m('mcopy',*sources,'::'+where)
    def write(name,data,where=''):
        if isinstance(data,str):data=data.replace('\r\n','\n').replace('\n','\r\n').encode('latin1')
        p=a.out/name;p.write_bytes(data);copy(where,p)
    def ini(name,changes):
        s=(a.windows/name).read_text(encoding='latin1')
        for key,value in changes.items():
            s,n=re.subn(r'^'+re.escape(key)+r'=.*$',lambda m:key+'='+value,s,count=1,flags=re.M|re.I)
            if n!=1:raise ValueError(key)
        return s
    m('mmd','::WINDOWS','::WINDOWS/SYSTEM')
    w='WINDOWS/'
    system=w+'SYSTEM/'
    copy(w,a.windows/'WIN.COM')
    for f in ('CGA.GR2','COMM.DRV','GDI.EXE','KERNEL.EXE','KEYBOARD.DRV','LZEXPAND.DLL',
              'NOMOUSE.DRV','SOUND.DRV','SYSTEM.DRV','USER.EXE','WIN87EM.DLL','WINOLDAP.MOD',
              'COURA.FON','HELVA.FON','TMSRA.FON'):
        copy(system,a.windows/'SYSTEM'/f)
    shell=bytearray(a.shell.read_bytes());ne=int.from_bytes(shell[60:64],'little')
    assert shell[:2]==b'MZ' and shell[ne:ne+2]==b'NE'
    shell[ne+62:ne+64]=b'\0\3'
    write('TSHELL.EXE',shell,w)
    copy(w,a.tsui)
    copy(system,a.build/'CPPANG.DRV')
    copy('',a.build/'witness/CPGATE.EXE')
    with ZipFile(a.repo/'downloads/FRESH/CGA.ZIP') as z:
        for f in ('CG1FIX.FON','CG1OEM.FON'):write(f,z.read('CGA/'+f),system)
    font=SourceFileLoader('cpui6',str(a.repo/'tools/RESUI/UI6.PY')).load_module()
    write('UI6SYS.FON',font.build(),system)
    write('TSHELL.INI','[Sounds]\nStartup=NONE\nExitChime=0\n[Startup]\nLoadRun=1\n',w)
    write('SYSTEM.INI',ini('SYSTEM.INI',{'display.drv':'CPPANG.DRV','286grabber':'CGA.GR2',
          'fonts.fon':'UI6SYS.FON','fixedfon.fon':'CG1FIX.FON','oemfonts.fon':'CG1OEM.FON',
          'type':'1','mouse.drv':'NOMOUSE.DRV','shell':'TSHELL.EXE'}),w)
    write('WIN.INI',ini('WIN.INI',{'load':'','run':r'C:\CPGATE.EXE','BorderWidth':'1'}),w)
    write('CONFIG.SYS','FILES=40\nBUFFERS=12\nSHELL=C:\\COMMAND.COM C:\\ /E:1024 /P\n')
    write('CPGATE.INI',f'[Test]\nExpected={a.expected}\n')
    write('AUTOEXEC.BAT','@echo off\nPATH C:\\WINDOWS;C:\\WINDOWS\\SYSTEM;C:\\;\n'
          'CD \\WINDOWS\nC:\\WINDOWS\\WIN.COM /R > C:\\START.TXT\n'
          'echo EXITED > C:\\DOS.OK\n')
    cfg=a.config.read_text()
    for name,value in (('gfxcard','plantronics'),('cpu_family','8088'),('cpu_speed','4772728')):
        cfg,n=re.subn(r'^'+name+r'\s*=.*$',name+' = '+value,cfg,flags=re.M)
        assert n==1,name
    (a.out/'machine.cfg').write_text(cfg)
    return m

def verify(out,expected):
    log=(out/'CPGATE.LOG').read_bytes().decode('ascii').splitlines()
    assert log==['IDENTITY=1','BEFORE_SIZE=1','CLIP=1','PIX_A=1','PIX_B=1','CORNER=1','RAW_BEFORE=1']+[f'GATE={expected}']*8+[
        'UNKNOWN_REFUSED=1','RAW_AFTER=1','AFTER_SIZE=1','RETAINED=1','HOME=1','STILL_RETAINED=1','PASS=1'],log
    before=(out/'CPBEFORE.BIN').read_bytes()
    after=(out/'CPAFTER.BIN').read_bytes()
    # Exact panned top-left physical pixel from logical (320,200): bright red, R=1 and I=1.
    assert len(before)==32768 and before==after
    assert ((before[0]>>6)&3,(before[0x4000]>>6)&3)==(2,1),before[:16]
    assert (out/'DOS.OK').read_text().strip()=='EXITED'
    print(f'Win3 CPPAN: gate={expected} x 8, same 640x400 logical rectangle, retained two corners/32 KiB, DOS returned.',flush=True)

def run(a):
    with a.lease.open('r+b') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX)
        m=stage(a)
        master,slave=pty.openpty()
        with (a.out/'host.log').open('wb') as host:
            proc=sp.Popen([a.box,'-N','-P',a.out,'-R',a.roms,'-L',a.out/'emu.log',a.out/'machine.cfg'],
                     stdin=slave,stdout=slave,stderr=host,start_new_session=True)
            os.close(slave)
            try:
                start=time.monotonic(); deadline=start+185; fast=False
                completed=False
                with (a.out/'console.log').open('wb') as con:
                    while proc.poll() is None and time.monotonic()<deadline:
                        if select.select([master],[],[],.25)[0]:
                            try:b=os.read(master,8192)
                            except OSError:break
                            con.write(b);con.flush()
                        if not fast and time.monotonic()-start>1:
                            os.write(master,b'fastfwd\n');fast=True
                        completed=m('mtype','::DOS.OK',check=False).strip()==b'EXITED'
                        if completed:break
                    os.write(master,b'screenshot\n')
                    time.sleep(.6)
                    os.write(master,b'exit\n')
                    proc.wait(timeout=8)
            finally:
                if proc.poll() is None:
                    proc.terminate()
                    try:proc.wait(timeout=5)
                    except sp.TimeoutExpired:proc.kill();proc.wait()
                os.close(master)
                for f in ('DOS.OK','CPGATE.LOG','CPBEFORE.BIN','CPAFTER.BIN','START.TXT'):
                    (a.out/f).write_bytes(m('mtype','::'+f,check=False))
        assert proc.returncode==0 and completed,(proc.returncode,completed)
    verify(a.out,a.expected)

if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    for n in ('repo','box','roms','config','lease','windows','shell','tsui','seed','build','out'):
        ap.add_argument('--'+n,type=lambda s:Path(s).resolve(),required=True)
    ap.add_argument('--expected',type=int,choices=(0,7),required=True)
    run(ap.parse_args())
