"""Observe two stock Windows 3.0 real-mode ColorPlus desktops, no switch."""
import argparse
from importlib.machinery import SourceFileLoader
from pathlib import Path
import re
import shutil
import subprocess as sp

HERE=Path(__file__).resolve().parent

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
    for f in ('WIN.COM','PROGMAN.EXE','PROGMAN.INI','MAIN.GRP','ACCESSOR.GRP','GAMES.GRP'):
        copy(w,a.windows/f)
    for f in ('CGA.GR2','COMM.DRV','GDI.EXE','KERNEL.EXE','KEYBOARD.DRV','LZEXPAND.DLL',
              'NOMOUSE.DRV','SOUND.DRV','SYSTEM.DRV','USER.EXE','WIN87EM.DLL','WINOLDAP.MOD',
              'COURA.FON','HELVA.FON','TMSRA.FON','CGASYS.FON','CGAFIX.FON','CGAOEM.FON'):
        copy(system,a.windows/'SYSTEM'/f)
    copy(system,a.driver)
    copy('',a.witness)
    write('SYSTEM.INI',ini('SYSTEM.INI',{'display.drv':a.driver.name,'286grabber':'CGA.GR2',
          'fonts.fon':'CGASYS.FON','fixedfon.fon':'CGAFIX.FON','oemfonts.fon':'CGAOEM.FON',
          'type':'1','mouse.drv':'NOMOUSE.DRV','shell':'PROGMAN.EXE'}),w)
    write('WIN.INI',ini('WIN.INI',{'load':'','run':r'C:\CPLAY.EXE','BorderWidth':'1'}),w)
    write('CONFIG.SYS','FILES=40\nBUFFERS=12\nSHELL=C:\\COMMAND.COM C:\\ /E:1024 /P\n')
    dims=a.expected,200 if a.expected==320 else 400
    write('CPLAY.INI',f'[Test]\nWidth={dims[0]}\nHeight={dims[1]}\n')
    write('AUTOEXEC.BAT','@echo off\nPATH C:\\WINDOWS;C:\\WINDOWS\\SYSTEM;C:\\;\n'
          'CD \\WINDOWS\nC:\\WINDOWS\\WIN.COM /R > C:\\START.TXT\n'
          'if exist C:\\CPLAY.LOG copy C:\\CPLAY.LOG C:\\CPGATE.LOG > NUL\n'
          'echo EXITED > C:\\DOS.OK\n')
    cfg=a.config.read_text()
    for name,value in (('gfxcard','plantronics'),('cpu_family','8088'),('cpu_speed','4772728')):
        cfg,n=re.subn(r'^'+name+r'\s*=.*$',name+' = '+value,cfg,flags=re.M)
        assert n==1,name
    (a.out/'machine.cfg').write_text(cfg)
    return m

def verify(out,w):
    assert w in (320,640),w
    h=200 if w==320 else 400
    log=(out/'CPGATE.LOG').read_bytes().decode('ascii').splitlines()
    user=[
        f'OBS USER_RAW_X={w}', f'OBS USER_RAW_Y={h}',
        f'OBS USER_FULL_X={w}', f'OBS USER_FULL_Y={h-16}',
        f'OBS USER_PUBLIC_FULL_X={w}', f'OBS USER_PUBLIC_FULL_Y={h-16}',
        f'OBS USER_DIM_X={w}', f'OBS USER_DIM_Y={h}',
        f'OBS USER_MAX_X={w+4}', f'OBS USER_MAX_Y={h+4}',
        f'OBS USER_TRACK_X={w+4}', f'OBS USER_TRACK_Y={h+4}',
        'OBS USER_FX=2', 'OBS USER_FY=2',
        f'OBS USER_CLIP_R={w}', f'OBS USER_CLIP_B={h}',
    ]
    exact=[f'WIDTH={w}',f'HEIGHT={h}','DESKTOP=1','GDI=1','GDI_WRONG_HEIGHT_REFUSED=1']+user+[
        'USER=1','OBS USER_FAIL=8','USER_WRONG_HEIGHT_REFUSED=1']
    if w==640:
        exact+=['PAN_NONZERO=1','NONZERO_GDI=1']+user+['NONZERO_USER=1','PAN_HOME=1']
    exact+=['NORMAL_FITS=1','OBS HEIGHT_ONLY_RECT=130,160,270,235','HEIGHT_ALONE_REFUSED=1',
            'PLACE_IDENTITY=1','HIDDEN_MAXIMIZED=1','HIDDEN_RESTORE_REFUSED=1',
            'OBS HIDDEN_TEST_NORMAL=130,110,270,185','OBS HIDDEN_TEST_SAVED=130,110,270,185',
            'HIDDEN_SAFE_ACCEPTED=1','PASS=1']
    assert log==exact,log
    assert (out/'DOS.OK').read_text().strip()=='EXITED'
    print(w,h,len(exact),'exact observation and placement log rows, DOS restored.')

if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    for n in ('box','roms','config','lease','windows','witness','driver','seed','out'):
        ap.add_argument('--'+n,type=lambda s:Path(s).resolve(),required=True)
    ap.add_argument('--expected',type=int,choices=(320,640),required=True)
    runner=SourceFileLoader('cp_layoutrun',str(HERE.parent/'win-preflight/RUNWIN.PY')).load_module()
    runner.stage=stage
    runner.verify=verify
    runner.run(ap.parse_args())
