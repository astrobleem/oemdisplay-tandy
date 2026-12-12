"""Observe redacted frames only during one owned stock GDI stimulus."""
import fcntl
import importlib.machinery
import json
import os
from pathlib import Path
import pty
import re
import select
import signal
import struct
import termios
import time

root=Path.cwd()
if Path('/dev/shm') not in root.parents:
    raise SystemExit('the isolated exact guest must be staged under /dev/shm')
guest=root/'C'
exe=Path(os.environ['XT_HEAVY_BIN']).resolve(strict=True)
for name in ('READY.TXT','DRAWING.TXT','DONE.TXT','HPENTRY.TXT','RETURN.OK'):
    assert not (guest/name).exists(), 'stale disposable guest marker'
assert (guest/'ARM.DAT').read_bytes()==b'0', 'unarmed fixture required'
frame = importlib.machinery.SourceFileLoader(
    'ehframe', str(Path(__file__).with_name('EHFRAME.PY'))).load_module()
target=re.compile(rb'OUTPUT=([0-9a-fA-F]{4}):([0-9a-fA-F]{4})\r?\n\Z')
regs=re.compile(rb'CS=([0-9A-F]{4}) +EIP=([0-9A-F]{8})')
prior=os.environ['XT_PRIOR_CSIP'].upper()
assert re.fullmatch('[0-9A-F]{4}:[0-9A-F]{4}',prior)
cs,ip=prior.split(':')
env=os.environ.copy()
env.update(TERM='xterm', SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy', HOME=str(root))
child,fd=pty.fork()
if child==0:
    fcntl.ioctl(0,termios.TIOCSWINSZ,struct.pack('HHHH',45,135,0,0))
    os.execve('/usr/bin/timeout',['timeout','-k','2s','28s',str(exe),'-silent','-exit','-conf',str(root/'watch.conf')],env)
buf=bytearray()
try:
    with (root/'terminal.private.log').open('wb') as log:
        def pump(span,predicate=lambda:False):
            cap=time.monotonic()+span
            while time.monotonic()<cap:
                if predicate(): return True
                if not select.select([fd],[],[],0.04)[0]: continue
                try: part=os.read(fd,65536)
                except OSError: break
                if not part: break
                log.write(part); log.flush(); buf.extend(part)
            return predicate()
        def cmd(text):
            os.write(fd,text.encode('ascii')+b'\r')
        assert pump(5,lambda:b'TYPE HELP (+ENTER)' in buf),'DOS DEBUGBOX not active'
        cur=len(buf)
        cmd('BP '+prior)
        assert pump(2,lambda:b'Set breakpoint at '+prior.encode() in buf[cur:]),'NO_PHYSICAL_BREAKPOINT_ACK'
        tossed=0
        armed=False
        hit=None
        limit=time.monotonic()+18
        ready=guest/'READY.TXT'
        drawing=guest/'DRAWING.TXT'
        drawdone=guest/'DONE.TXT'
        seen=[]
        while time.monotonic()<limit and not (guest/'RETURN.OK').exists():
            cursor=len(buf)
            cmd('RUN')
            # Guest writes these marker files using normal Win16 file APIs.
            # Its input byte remains held until the same live export agrees.
            def check():
                global hit,armed
                if not armed and ready.exists() and (guest/'HPENTRY.TXT').exists():
                    m=target.fullmatch((guest/'HPENTRY.TXT').read_bytes())
                    if m:
                        live=b':'.join(m.groups()).decode().upper()
                        if live!=prior:
                            raise RuntimeError('SAME_RUN_LOADER_MISMATCH '+live)
                        with (guest/'ARM.DAT').open('r+b',buffering=0) as trigger:
                            assert trigger.write(b'G')==1
                        armed=True
                for rs,ri in regs.findall(buf[cursor:]):
                    if rs.decode()==cs and int(ri,16)==int(ip,16):
                        hit=rs.decode()+':'+ri.decode()[-4:]
                        return True
                # curses writes changed register fields separately. Require
                # both the exact active-instruction highlight AND rendered
                # CS/EIP updates from this run interval before stack capture.
                now=buf[cursor:]
                ep=f'{int(ip,16):08X}'.encode()
                address=cs.encode()+b':'+ep
                if (b'\x1b[42m'+address in now and
                    b'CS='+cs.encode() in now and
                    b'\x1b[43G'+ep in now):
                    hit=cs+':'+ip
                    return True
                return (guest/'RETURN.OK').exists()
            state=pump(7.0,check)
            if not state: break

            if hit and armed and drawing.exists() and not drawdone.exists():
                dump=root/'MEMDUMP.BIN'
                assert not dump.exists(),'STALE_STACK_DUMP'
                cmd('MEMDUMPBIN SS:SP 20')
                assert pump(2.5,lambda:dump.exists() and dump.stat().st_size==32),'NO_EXACT_STACK_FRAME'
                try: values=frame.decode(dump.read_bytes(),hit,prior)
                finally: dump.unlink(missing_ok=True)
                seen.append(values)
                print('STOCK_TOUTPUT '+json.dumps(values,sort_keys=True),flush=True)
                if values['style']==4 or len(seen)>=8:
                    cmd('BPDEL *'); pump(0.12); cmd('RUN')
                    break
                hit=None
                continue
            if hit and drawdone.exists():
                cmd('BPDEL *'); pump(0.12); cmd('RUN')
                break
            if hit:
                tossed+=1
                hit=None
                if tossed>=60: break
        print('BOUND_FRAMES=%d STYLE4=%d SKIPPED_STARTUP=%d'%(
            len(seen),sum(v['style']==4 for v in seen),tossed),flush=True)
        assert pump(5,lambda:(guest/'RETURN.OK').exists()),'NO_DOS_RETURN'
        output=(guest/'EHSTOCK.LOG').read_text()
        assert 'WITNESS_PASS=1' in output and 'STOCK_DRAW=1' in output,output
        markers=('APP_OWNED_GATE=1','MARK_CALL_DONE=1','DC_RELEASED=1','WINDOW_CLOSED=1')
        assert all(m in output for m in markers),output
        print('STOCK DRAW AND CLEAN DOS_RETURN')
        pump(.55)
finally:
    (root/'MEMDUMP.BIN').unlink(missing_ok=True)
    (root/'terminal.private.log').unlink(missing_ok=True)
    pid,_=os.waitpid(child,os.WNOHANG)
    if pid==0:
        try: os.killpg(child,signal.SIGTERM)
        except ProcessLookupError: pass
        os.waitpid(child,0)
