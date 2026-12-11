#!/usr/bin/env python3
"""Run an independent Notepad repaint/input test on a disposable PCjr guest."""
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
from zipfile import ZipFile

parser=argparse.ArgumentParser(description=__doc__)
for key in ('dosbox','windows','pcjrset','driver','panel','witness','out'):
    parser.add_argument('--'+key,type=Path,required=True)
parser.add_argument('--home',type=int,choices=(160,320),required=True)
parser.add_argument('--border',type=int,choices=(1,3),default=1)
neg=parser.add_mutually_exclusive_group()
neg.add_argument('--noinput',action='store_true')
neg.add_argument('--nopaint',action='store_true')
a=parser.parse_args()
dest=a.out.resolve()
if any(x in str(dest) for x in ('"', '\r','\n')):raise ValueError('invalid DOS mount')
dest.mkdir()
w=dest/'WINDOWS'
shutil.copytree(a.windows,w)
s=w/'SYSTEM'
with ZipFile(a.pcjrset) as z:
    for name in ('JRGRAB.GR2','XTESYS.FON','XTEFIX.FON','XTEOEM.FON'):
        (s/name).write_bytes(z.read('PCJREXP/'+name))
    (dest/'JRGUARD.COM').write_bytes(z.read('PCJREXP/JRGUARD.COM'))
    (w/'WIN.COM').write_bytes((s/'WIN.CNF').read_bytes()+z.read('PCJREXP/XTSTATIC.LGO')+z.read('PCJREXP/WXTSPL01.RLE'))
shutil.copyfile(a.driver,s/'TNDYJR.DRV')
shutil.copyfile(a.panel,dest/'WINVIEW.EXE')
shutil.copyfile(a.witness,dest/'APPCHK.EXE')
(dest/'APPCHK.TAG').write_bytes(b'DISPOSABLE APPTEST')
def ini(p,opts):
    t=p.read_text(encoding='latin1')
    for k,v in opts.items():
        t,c=re.subn('^'+re.escape(k)+'=.*$', lambda m:k+'='+v,t,count=1,flags=re.I|re.M)
        if c!=1:raise ValueError('missing '+k)
    return t
def store(p,t):
    p.write_bytes(t.replace('\r\n','\n').replace('\n','\r\n').encode('latin1'))
p=w/'SYSTEM.INI'
store(p,ini(p,{'display.drv':'TNDYJR.DRV','286grabber':'JRGRAB.GR2','fonts.fon':'XTESYS.FON','fixedfon.fon':'XTEFIX.FON','oemfonts.fon':'XTEOEM.FON','type':'1','mouse.drv':'NOMOUSE.DRV','shell':'PROGMAN.EXE'}))
p=w/'WIN.INI'
store(p,ini(p,{'load':'','run':'','BorderWidth':str(a.border)}).rstrip()+'\n\n[PCjr Width]\nStartWidth='+str(a.home)+'\n')
conf=dest/'run.conf'
conf.write_text(f'''[sdl]
output=surface
[dosbox]
machine=pcjr
memsizekb=640
[cpu]
core=normal
cputype=8086_prefetch
cycles=fixed 200000
[mixer]
nosound=true
[midi]
mididevice=none
[serial]
serial1=disabled
serial2=disabled
[dos]
xms=false
ems=false
umb=false
[autoexec]
mount c "{dest}"
c:
cd \\WINDOWS
set PATH=C:\\WINDOWS;C:\\WINDOWS\\SYSTEM;Z:\\;
C:\\JRGUARD.COM > C:\\GUARD.TXT
if errorlevel 1 exit
C:\\WINDOWS\\WIN.COM /R C:\\APPCHK.EXE {'/NOINPUT' if a.noinput else '/NOPAINT' if a.nopaint else ''} > C:\\WINSTART.TXT
echo RETURNED > C:\\DOS.OK
exit
''',encoding='ascii')
with (dest/'emu.log').open('wb') as f:
    subprocess.run([str(a.dosbox.resolve()),'-nopromptfolder','-conf',str(conf)],env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),timeout=90,stdout=f,stderr=subprocess.STDOUT,check=True)
log=(dest/'APPCHK.LOG').read_text()
print(log)
widths=[320 if a.home==160 else 160,a.home]*2
acks=re.findall(r'^APPACK width=(\d+) note=([0-9A-Fa-f]+) edit=([0-9A-Fa-f]+) text=(\w+) ink=6$',log,re.M)
assert 'held by a DOS system block' in (dest/'GUARD.TXT').read_text()
assert (dest/'DOS.OK').read_text().strip()=='RETURNED'
panel_log=(dest/'VIEWQA.LOG').read_text()
observed=re.findall(r"^PANEL WIDTH expected=(\d+) BIOS=(\d+) GDI=(\d+) USER=(\d+) desk=(\d+) ok=1$",panel_log,re.M)
assert [tuple(map(int,row)) for row in observed]==[(w,8 if w==160 else 9,w,w,w) for w in (widths[:1] if a.noinput or a.nopaint else widths)]
assert 'LAYOUT PREFLIGHT REFUSED' not in panel_log and 'PCJR MODE REFUSED' not in panel_log
if a.noinput or a.nopaint:
    assert not acks and f'RESULT pass=0 completed=0 state={3 if a.noinput else 4} width={widths[0]}' in log
else:
    assert [int(a[0]) for a in acks]==widths and [a[3] for a in acks]==['W','WI','WID','WIDE']
    assert len({a[1:3] for a in acks})==1 and all(int(v,16) for v in acks[0][1:3])
    assert f'RESULT pass=1 completed=4 state=1 width={a.home}' in log
