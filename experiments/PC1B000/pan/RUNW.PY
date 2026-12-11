"""Test both cold profiles with the same driver on the private PC1 B000 model."""
import argparse
import fcntl
import os
from pathlib import Path
import pty
import re
import select
import shutil
import subprocess as sp
import time

COMMON='PROGMAN PRIVATE_PROFILE STOCK_GEOMETRY SAME_BACKING START_HOME SIXTEEN_INKS_BOTH_BANKS BASE_PAINT APP_CLIP RESTORE_CLIP CLIPPED_HOME_BOTH_BANKS'.split()
FIXED=['FIXED_REFUSES']
FULL='HIDDEN_PAINT_UNTOUCHED HIDDEN_LOGICAL PAN_ODD EDGE_GREEN NEXT_PIXEL_HIDDEN_ONE_NIBBLE PAN_EDGE OUT_OF_RANGE_REFUSED'.split()
END='HELD_STOCK_GEOMETRY FRESH_STOCK_GEOMETRY SHAPE_OFFSCREEN CURSOR_ONLY_TARGET_NIBBLE CURSOR_OVER_REDRAW CURSOR_DISAPPEARS CURSOR_SAVED_UNDER_RESTORED RETURN_HOME PASS'.split()

def result(lines,width):
    assert [s for s in lines if not s.startswith('OBS ')]==[
        n+'=1' for n in COMMON+(FIXED if width==160 else FULL)+END],lines
    h=200 if width==160 else 240
    observations = [f'OBS DESKTOP={width},{h}',f'OBS CAPS={width},{h}','OBS BACKING=160,384']
    if width==320:
        observations += ['OBS EDGE_PAIR=12,10','OBS EDGE_ADJACENT=12,15']
    assert [s for s in lines if s.startswith('OBS ')]==observations,lines

def stock_observation(lines,width):
    h=200 if width==160 else 240
    names=('DESKTOP REAL_SYSTEM_FONT GDI GDI_WRONG_HEIGHT_REFUSED USER USER_WRONG_HEIGHT_REFUSED').split()
    if width==320:names+='PAN_NONZERO NONZERO_GDI NONZERO_USER PAN_HOME'.split()
    names+='NORMAL_FITS HEIGHT_ALONE_REFUSED PLACE_IDENTITY HIDDEN_MAXIMIZED HIDDEN_RESTORE_REFUSED HIDDEN_SAFE_ACCEPTED PASS'.split()
    expect=[f'WIDTH={width}',f'HEIGHT={h}','PROFILE_ID=1']+[k+'=1' for k in names]
    assert [s for s in lines if not s.startswith('OBS ')]==expect,lines
    rows=[line for line in lines if line.startswith('OBS ')]
    exact={
       'CAP_MM_X':'240','CAP_MM_Y':'180','CAP_METRIC_X':str(width),'CAP_METRIC_Y':str(-h),
       'USER_RAW_X':str(width),'USER_RAW_Y':str(h),'USER_FULL_X':str(width),'USER_PUBLIC_FULL_X':str(width),
       'USER_DIM_X':str(width),'USER_DIM_Y':str(h),'USER_MAX_X':str(width+4),'USER_MAX_Y':str(h+4),
       'USER_TRACK_X':str(width+4),'USER_TRACK_Y':str(h+4),'USER_FX':'2','USER_FY':'2',
       'USER_CLIP_R':str(width),'USER_CLIP_B':str(h),
       'HEIGHT_ONLY_RECT':'20,160,122,235',
       'HIDDEN_TEST_NORMAL':'20,110,122,185','HIDDEN_TEST_SAVED':'20,110,122,185',
    }
    for k,want in exact.items():
        got=[line.split('=',1)[1] for line in rows if line.startswith('OBS '+k+'=')]
        assert got and set(got)=={want},(k,got,rows)
    font=dict(line[4:].split('=',1) for line in rows if line.startswith('OBS SYSTEM_'))
    assert font.keys()=={'SYSTEM_HEIGHT','SYSTEM_ASCENT','SYSTEM_LEADING','SYSTEM_FULLSCREEN_DELTA'}
    gap=int(font['SYSTEM_FULLSCREEN_DELTA'])
    assert 0<gap<=32 and int(font['SYSTEM_HEIGHT'])>=int(font['SYSTEM_ASCENT'])>0,font
    for k in ('USER_FULL_Y','USER_PUBLIC_FULL_Y'):
        matches=[line.split('=',1)[1] for line in rows if line.startswith('OBS '+k+'=')]
        assert matches and set(matches)=={str(h-gap)},(k,matches,rows)
    return font

def owned_result(lines):
    keys=('OWNED_SHELL IDENTITY SYSTEM_FONT START_SIZE WRONG_PAIR OUTSIDE_REFUSED HIDDEN_PLACEMENT HIDDEN_REFUSED '
          'APP_CLIP_REFUSED SAVED_DC_REFUSED SAVED_DC_KEPT CUSTOM_CURSOR_REFUSED WATCH_PIXELS FAR RAW_BEFORE '
          'TARGET TARGET_CURSOR NORMAL_POSTCHECK RETURN_RESTORED RETURN_CURSOR ROUNDTRIP RAW_AFTER_ROUNDTRIP FORCED_TARGET '
          'FORCED_TARGET_CURSOR FORCED_POSTCHECK_REFUSED ROLLBACK_RESTORED ROLLBACK_CURSOR FORCED_ROLLBACK RAW_AFTER_ROLLBACK WINDOW_KEPT PASS').split()
    rows=[s for s in lines if s.startswith('OBS ')]
    assert [s for s in lines if not s.startswith('OBS ')]==[k+'=1' for k in keys],lines
    assert not any(s.startswith(('OBS USER_FAIL','OBS USER_INIT_PAGE','OBS USER_MOVE_PAGE')) for s in rows),rows
    shapes=[s for s in rows if s.startswith(('OBS USER_RAW_X=','OBS USER_RAW_Y='))]
    pairs=[(320,240),(320,240),(320,240),(320,240),(160,200),(160,200),(320,240),(320,240),(160,200),(320,240)]
    assert shapes==[s for w,h in pairs for s in (f'OBS USER_RAW_X={w}',f'OBS USER_RAW_Y={h}')],shapes
    assert 'OBS HIDDEN=20,160,122,235' in rows,rows
    font=[s for s in rows if s.startswith('OBS SYSTEM_')]
    assert font==['OBS SYSTEM_HEIGHT=8','OBS SYSTEM_ASCENT=7','OBS SYSTEM_LEADING=0',
                  'OBS SYSTEM_FULLSCREEN_DELTA=9'],font
    return rows

def stage(a,out,width):
    out.mkdir()
    image=out/'disk.img'
    shutil.copyfile(a.seed,image)
    def m(prog,*args):
        return sp.run([prog,'-i',str(image)+'@@8704',*map(str,args)],stdout=sp.PIPE,
                      stderr=sp.PIPE,check=prog!='mtype').stdout
    def write(name,data,where=''):
        path=out/name
        path.write_bytes(data.replace('\r\n','\n').replace('\n','\r\n').encode('latin1'))
        m('mcopy',path,'::'+where)
    def ini(name,changes):
        text=(a.windows/name).read_text(encoding='latin1')
        for k,v in changes.items():
            text,n=re.subn(r'^'+re.escape(k)+r'=.*$',lambda m:k+'='+v,text,count=1,flags=re.I|re.M)
            if n!=1:raise ValueError(k)
        return text
    m('mmd','::WINDOWS','::WINDOWS/SYSTEM')
    w='WINDOWS/'
    sd=w+'SYSTEM/'
    for n in ('WIN.COM','PROGMAN.EXE','PROGMAN.INI','MAIN.GRP','ACCESSOR.GRP','GAMES.GRP'):
        m('mcopy',a.windows/n,'::'+w)
    for n in ('CGA.GR2','COMM.DRV','GDI.EXE','KERNEL.EXE','KEYBOARD.DRV','LZEXPAND.DLL',
              'NOMOUSE.DRV','SOUND.DRV','SYSTEM.DRV','USER.EXE','WIN87EM.DLL','WINOLDAP.MOD',
              'COURA.FON','HELVA.FON','TMSRA.FON','CGASYS.FON','CGAFIX.FON','CGAOEM.FON'):
        m('mcopy',a.windows/'SYSTEM'/n,'::'+sd)
    m('mcopy',a.driver,'::'+sd+'PC1PAN.DRV')
    m('mcopy',a.witness,'::P1WIN.EXE')
    shell=r'C:\P1WIN.EXE' if a.transaction else 'PROGMAN.EXE'
    command='' if a.transaction else r'C:\P1WIN.EXE'
    write('SYSTEM.INI',ini('SYSTEM.INI',{'display.drv':'PC1PAN.DRV','286grabber':'CGA.GR2',
          'fonts.fon':'CGASYS.FON','fixedfon.fon':'CGAFIX.FON','oemfonts.fon':'CGAOEM.FON',
          'type':'1','mouse.drv':'NOMOUSE.DRV','shell':shell}),w)
    extra='' if width==160 else '\n[PC1 viewport]\nDesktopWidth=320\n'
    write('WIN.INI',ini('WIN.INI',{'load':'','run':command,'BorderWidth':'1'}).rstrip()+'\n'+extra,w)
    write('CONFIG.SYS','FILES=40\nBUFFERS=12\nSHELL=C:\\COMMAND.COM C:\\ /E:1024 /P\n')
    write('P1WIN.INI',f'[Test]\nWidth={width}\n')
    write('AUTOEXEC.BAT','@echo off\nPATH C:\\WINDOWS;C:\\WINDOWS\\SYSTEM;C:\\;\n'
        'CD \\WINDOWS\nC:\\WINDOWS\\WIN.COM /R > C:\\START.TXT\n'
        'if exist C:\\CPLAY.LOG copy C:\\CPLAY.LOG C:\\RESULT.LOG > NUL\n'
        'echo EXITED > C:\\DOS.OK\n')
    cfg=a.config.read_text()
    for n,v in (('gfxcard','v6355d'),('cpu_family','8088'),('cpu_speed','4772728'),('display_type','2')):
        cfg,k=re.subn(r'^'+n+r'\s*=.*$',n+' = '+v,cfg,flags=re.M)
        assert k==1,n
    (out/'machine.cfg').write_text(cfg)
    return m

def run(a,width):
    out=a.out/str(width)
    m=stage(a,out,width)
    with a.lease.open('r+b') as lease,(out/'host.log').open('wb') as host:
        fcntl.flock(lease,fcntl.LOCK_EX)
        master,slave=pty.openpty()
        proc=sp.Popen([a.box,'-N','-P',out,'-R',a.roms,'-L',out/'emu.log',out/'machine.cfg'],
                     stdin=slave,stdout=slave,stderr=host,start_new_session=True)
        os.close(slave)
        mark=b''
        try:
            start=time.monotonic();fast=False
            with (out/'console.log').open('wb') as con:
                while proc.poll() is None and time.monotonic()-start<150:
                    if select.select([master],[],[],.20)[0]:
                        try:con.write(os.read(master,4096));con.flush()
                        except OSError:break
                    if not fast and time.monotonic()-start>1:
                        os.write(master,b'fastfwd\n');fast=True
                    mark=m('mtype','::DOS.OK').strip()
                    if mark:break
                os.write(master,b'screenshot\n');time.sleep(.4)
                os.write(master,b'exit\n');proc.wait(timeout=8)
        finally:
            if proc.poll() is None:
                proc.terminate()
                try:proc.wait(timeout=5)
                except sp.TimeoutExpired:proc.kill();proc.wait()
            os.close(master)
            outputs=('RESULT.LOG','CPLAY.LOG','DOS.OK','START.TXT')
            if a.transaction:outputs+=('RAW0.BIN','RAW1.BIN','RAW2.BIN')
            for name in outputs:
                (out/name).write_bytes(m('mtype','::'+name))
    assert (proc.returncode,mark)==(0,b'EXITED'),(proc.returncode,mark)
    mode=re.findall(r'mode 03d([89])=([0-9a-f]{2})',(out/'host.log').read_text(errors='replace').lower())
    paired=[(v,c) for ((p,v),(q,c)) in zip(mode,mode[1:]) if p=='8' and q=='9' and v=='4a']
    assert paired==[('4a','00')] and [v for p,v in mode if p=='8'][-1] in ('29','09'),mode
    lines=(out/'RESULT.LOG').read_text().splitlines()
    if a.transaction:
        owned_result(lines)
        raw=[(out/f'RAW{i}.BIN').read_bytes() for i in range(3)]
        assert len(raw[0])==16384 and raw[0]==raw[1]==raw[2] and raw[0][0]>>4==9
        print('Owned Win3 PC1 round trip and forced rollback; live cursor and retained application ink; all 16 KiB match; clean DOS.',flush=True)
        return
    if a.observation:
        val=stock_observation(lines,width)
        print(f'{width}: exact stock PC1 GDI and USER geometry, placements and native System font: {val}',flush=True)
        return val
    result(lines,width)
    print(f'{width}: exact stock Windows geometry, B000 160x200x16, clip and cursor save-under; DOS restored.',flush=True)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('box','roms','config','lease','seed','windows','driver','witness','out'):
        p.add_argument('--'+n,type=lambda s:Path(s).resolve(),required=True)
    p.add_argument('--width',type=int,choices=(160,320))
    p.add_argument('--observation',action='store_true')
    p.add_argument('--transaction',action='store_true')
    p.add_argument('--layout-proof',type=lambda s:Path(s).resolve())
    a=p.parse_args()
    if a.transaction:
        if a.observation or a.width==160 or not a.layout_proof:
            p.error("Owned mode requires both cold observation logs and starts in the 320x240 profile")
        observations=[]
        for w in (160,320):
            d=a.layout_proof/str(w)
            assert (d/'DOS.OK').read_text().strip()=='EXITED',d
            observations.append(stock_observation((d/'RESULT.LOG').read_text().splitlines(),w))
        assert observations[0]==observations[1],observations
    a.out.mkdir()
    results=[run(a,w) for w in ((320,) if a.transaction else ((a.width,) if a.width else (160,320)))]
    if a.observation and len(results)==2:
        assert results[0]==results[1],results
