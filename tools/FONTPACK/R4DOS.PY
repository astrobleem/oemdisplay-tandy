"""Run the EXR4 installer, repair and undo programs on synthetic Windows files.

No Microsoft file is needed or used. The harness builds a small stand-in for
C:\\WINDOWS whose SYSTEM.DRV and SETUP.INF are filler text padded to the size
and CRC32 the DOS programs look for, and compiles one private SETUP.EXE whose
WIN.CNF SHA-256 names the stand-in loader. FIXXT, CPSET, RESERVE, XTCLEAN and
every batch file are the packet's own bytes. The stand-in loader only prints a
line, so this proves file handling, messages and undo. It does not run Windows
and says nothing about drivers or hardware.

  python3 -B tools/FONTPACK/R4DOS.PY --packet EX-PACKET --watcom OW19 --lock EMU.LOCK --out FRESH-DIR
"""
from pathlib import Path
import argparse
import hashlib
import json
import os
import random
import shutil
import subprocess
import sys
import time
import zipfile
import zlib

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
LOCK = ROOT/'src/xtpan/EMULOCK.PY'
SYSTEM_DRV = (2784, 0x3ff05fec)
SETUP_INF = (50547, 0xcd5e2ec9)
CNF_SHA = b'371bd1935f84505d61873f1e08a17b858d667a5149d71995d4285c6f17782bdb'
CNF_CRC = b'CNF_CRC 0x3013642dUL'
STARTED = 'STAND-IN WINDOWS LOADER REACHED'


def require(ok, msg):
    if not ok:
        raise AssertionError(msg)


def forge(prefix, size, want, text=False):
    """Pad prefix to size so that its CRC32 is want (four solved bytes)."""
    table = []
    for i in range(256):
        c = i
        for _ in range(8):
            c = (c >> 1) ^ 0xedb88320 if c & 1 else c >> 1
        table.append(c)
    high = {t >> 24: i for i, t in enumerate(table)}
    rng = random.Random(size)
    tail = b'\r\n' if text else b''
    for _ in range(200000):
        fill = bytes(rng.choice(b'abcdefghijklmnopqrstuvwxyz') for _ in range(size-len(prefix)-4-len(tail)))
        if text:
            fill = b'; ' + b'\r\n; '.join(fill[i:i+60] for i in range(0, len(fill), 65))
            fill = (fill + b'x'*size)[:size-len(prefix)-4-len(tail)]
        head = prefix + fill
        # Run the target CRC backwards over the tail and the four unknown bytes.
        state = want ^ 0xffffffff
        for b in reversed(tail):
            i = high[state >> 24]
            state = ((state ^ table[i]) << 8 | i ^ b) & 0xffffffff
        now = zlib.crc32(head) ^ 0xffffffff
        idx, s = [], state
        for _ in range(4):
            i = high[s >> 24]
            idx.append(i)
            s = ((s ^ table[i]) << 8) & 0xffffffff
        patch, c = [], now
        for i in reversed(idx):
            patch.append((c ^ i) & 255)
            c = (c >> 8) ^ table[i]
        data = head + bytes(patch) + tail
        if zlib.crc32(data) == want and (not text or all(b > 32 and b != 127 for b in patch)):
            require(len(data) == size, 'Forged length differs')
            return data
    raise AssertionError('No printable CRC solution found')


def loader():
    message = (STARTED + '\r\n$').encode()
    code = b'\xba\x0c\x01\xb4\x09\xcd\x21\xb8\x00\x4c\xcd\x21'
    return (code + message).ljust(3456, b'\0')


SYSTEM_INI = (b'[boot]\r\nshell=PROGMAN.EXE\r\nnetwork.drv=\r\nsystem.drv=system.drv\r\nmouse.drv=mouse.drv\r\n'
              b'display.drv=cga.drv\r\nkeyboard.drv=keyboard.drv\r\nsound.drv=sound.drv\r\ncomm.drv=comm.drv\r\n'
              b'fonts.fon=cgasys.fon\r\nfixedfon.fon=cgafix.fon\r\noemfonts.fon=cgaoem.fon\r\n'
              b'286grabber=cga.gr2\r\n\r\n[keyboard]\r\nsubtype=\r\ntype=4\r\n\r\n[boot.description]\r\n'
              b'system.drv=MS-DOS or PC-DOS System\r\nkeyboard.typ=Enhanced 101\r\nmouse.drv=Microsoft\r\n'
              b'display.drv=CGA\r\n\r\n[386enh]\r\nlong=' + b'q'*420 + b'\r\nEMMExclude=A000-BFFF')
# WIN.INI is only edited while one of the project's Tandy displays is selected.
TANDY_INI = SYSTEM_INI.replace(b'display.drv=cga.drv', b'display.drv=TANDY88.DRV')
WIN_INI = (b'[windows]\r\nload=C:\\APPS\\KEEP.EXE\r\nrun=C:\\APPS\\ALSO.EXE\r\nBorderWidth=3\r\n\r\n'
           b'[ports]\r\nCOM1:=9600,n,8,1\r\n[MyApp]\r\nHistory=' + b'z'*700 + b'\r\nLast=1\r\n')


class Bench:
    def __init__(self, a):
        self.a, self.out = a, a.out
        a.out.mkdir(parents=True, exist_ok=False)
        packets = list(a.packet.glob('WXTEX*.ZIP'))
        require(len(packets) == 1, 'Expected one WXTEX*.ZIP in '+str(a.packet))
        with zipfile.ZipFile(packets[0]) as z:
            self.packet = {n: z.read(n) for n in z.namelist()}
        with zipfile.ZipFile(HERE/'BIN/WINXT.ZIP') as z:
            self.grabber = z.read('WINXT/CGA.GR2')
        self.inf = forge(b'[setup]\r\n[keyboard.drivers]\r\nxtkbd = a:TNDYK3.DRV\r\nxtwheel = a:WHEEL.DRV\r\n'
                         b'[io.device]\r\n[machine]\r\n    "Tandy 1000 EX/HX (WindowsXT)","78"\r\n', *SETUP_INF, text=True)
        self.oldinf = (b'[setup]\r\n; stand-in for the original retail SETUP.INF\r\n' + b'; o\r\n'*9000)[:49046]
        self.sysdrv = forge(b'STAND-IN SYSTEM DRIVER', *SYSTEM_DRV)
        self.oldsound = b'ORIGINAL SOUND DRIVER STAND-IN'*90
        self.setup = self.private_setup()
        self.count = 0

    def private_setup(self):
        work = self.out/'native'
        shutil.copytree(self.a.packet/'native', work)
        for p in work.glob('*.EXE'):
            p.unlink()
        text = (work/'SETFILES.H').read_bytes()
        require(text.count(CNF_SHA) == text.count(CNF_CRC) == 1, 'Loader identity anchor changed')
        text = text.replace(CNF_SHA, hashlib.sha256(loader()).hexdigest().encode())
        (work/'SETFILES.H').write_bytes(text.replace(CNF_CRC, b'CNF_CRC 0x%08xUL' % zlib.crc32(loader())))
        env = dict(os.environ, WATCOM=str(self.a.watcom), INCLUDE=str(self.a.watcom/'h'),
                   PATH=str(self.a.watcom/'binl')+os.pathsep+os.environ['PATH'])
        subprocess.run(['wcl', '-zq', '-bt=dos', '-0', '-os', '-ml', '-zc', '-fe=SETUP.EXE', 'SETUP.C'],
                       cwd=work, env=env, check=True, stdout=subprocess.DEVNULL)
        return (work/'SETUP.EXE').read_bytes()

    def drive(self, name, inf=None, ini=SYSTEM_INI, win=WIN_INI, sound=True):
        c = self.out/name/'C'
        for d in ('WINDOWS/SYSTEM', 'INSTALL'):
            (c/d).mkdir(parents=True)
        for n, b in self.packet.items():
            p = c/'INSTALL'/n
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_bytes(self.setup if n == 'SETUP.EXE' else b)
        w = c/'WINDOWS'
        for n, b in (('SYSTEM.INI', ini), ('WIN.INI', win), ('WIN.COM', loader()), ('SYSTEM/KERNEL.EXE', b'MZ'),
                     ('SYSTEM/WIN.CNF', loader()), ('SYSTEM/CGA.GR2', self.grabber),
                     ('SYSTEM/SYSTEM.DRV', self.sysdrv), ('SYSTEM/SETUP.INF', inf or self.inf)):
            (w/n).write_bytes(b)
        if sound:
            (w/'SYSTEM/SOUND.DRV').write_bytes(self.oldsound)
        (c/'Y.TXT').write_bytes(b'Y\r\n')
        (c/'N.TXT').write_bytes(b'N\r\n')
        return c

    def run(self, c, commands, seconds=150, free=None, machine='tandy'):
        """Each command's screen text goes to its own file; return them all."""
        self.count += 1
        tag = f'{c.parent.name}-{self.count}'
        lines = ['@ECHO OFF', 'C:']
        for i, x in enumerate(commands):
            lines.append(f'{x} > C:\\OUT{i}.TXT')
            lines += [f'IF ERRORLEVEL 1 ECHO FAILED > C:\\RC{i}.TXT', 'CD \\']
        lines += ['ECHO END > C:\\END.TXT', 'EXIT']
        for p in list(c.glob('OUT*.TXT'))+list(c.glob('RC*.TXT'))+list(c.glob('END.TXT')):
            p.unlink()
        (c/'RUN.BAT').write_bytes(('\r\n'.join(lines)+'\r\n').encode())
        mount = f'mount c "{c}"' + (f' -freesize {free}' if free else '')
        conf = self.out/(tag+'.conf')
        conf.write_text('\n'.join([
            '[sdl]', 'output=surface', '[dosbox]', f'machine={machine}', 'memsize=0', 'memsizekb=640',
            'allow more than 640kb base memory=false', '[cpu]', 'core=normal', 'cputype=8086_prefetch',
            'cycles=fixed 200000', '[dos]', 'ver=5.0', 'xms=false', 'ems=false', 'umb=false', '[autoexec]',
            mount, 'c:', 'call C:\\RUN.BAT', 'exit', '']))
        env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
        status = self.out/(tag+'.json')
        command = [sys.executable, '-B', str(LOCK), '--lock', str(self.a.lock), '--seconds', str(seconds),
                   '--status', str(status), '--purpose', tag, '--', self.a.dosbox, '-conf', str(conf),
                   '-fastlaunch', '-nomenu', '-exit']
        until = time.monotonic()+self.a.wait
        while True:
            r = subprocess.run(command, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            if not json.loads(status.read_text()).get('refused') or time.monotonic() >= until:
                break
            time.sleep(2)
        found = {p.name.upper(): p for p in c.iterdir()}
        require('END.TXT' in found, f'{tag}: guest did not finish (emulator status {r.returncode}); see {status}')
        result = []
        for i in range(len(commands)):
            text = found[f'OUT{i}.TXT'].read_bytes().decode('cp437').replace('\r\n', '\n').replace('\r', '\n')
            failed = f'RC{i}.TXT' in found and b'FAILED' in found[f'RC{i}.TXT'].read_bytes()
            result.append((not failed, text))
        return result


def snapshot(c, *names):
    return {n: (c/'WINDOWS'/n).read_bytes() if (c/'WINDOWS'/n).exists() else None for n in names}


FOUR = ('SYSTEM.INI', 'WIN.INI', 'SYSTEM/SETUP.INF', 'SYSTEM/SOUND.DRV')


def tests(b):
    w = 'C:\\WINDOWS'

    def install(name, **kw):
        """SETUP UPDATE staging, then the retail SETUP.INF, then the real SETUPXT."""
        c = b.drive(name, **kw)
        r = b.run(c, ['C:\\INSTALL\\SETUP.EXE UPDATE C:\\WINDOWS /PREP'])
        require(r[0][0] and 'preparation: 143 verified files' in r[0][1], 'Staging failed:\n'+r[0][1][-900:])
        (c/'WINDOWS/SYSTEM/SETUP.INF').write_bytes(b.oldinf)
        return c

    def full_undo():
        c = install('undo', ini=TANDY_INI)
        for n in ('UNDOXT.BAT', 'STARTXT.BAT', 'FIXXT.BAT', 'WINXT/TROUBLE.TXT', 'WINXT/UNDOXT.BAT'):
            require((c/n).is_file(), 'Not installed: '+n)
        before = snapshot(c, *FOUR)
        r = b.run(c, ['COMMAND /C C:\\SETUPXT.BAT'])
        text = r[0][1]
        require('Saved your original Windows settings' in text, 'No save before install:\n'+text)
        require(text.index('Saved your original') < text.index('Repair/copy only'), 'Save ran after the install')
        require(STARTED in text, 'Launch chain did not reach the loader:\n'+text[-900:])
        after = snapshot(c, *FOUR)
        require(all(after[n] != before[n] for n in FOUR), 'Install did not replace all four files')
        ini = after['SYSTEM.INI']
        require(b'shell=TSHELL.EXE' in ini and b'long='+b'q'*420+b'\r\n' in ini and b'EMMExclude=A000-BFFF' in ini,
                'SYSTEM.INI edit lost an unrelated line')
        require(b'History='+b'z'*700+b'\r\nLast=1' in after['WIN.INI'] and b'KEEP.EXE' in after['WIN.INI'],
                'WIN.INI edit lost an unrelated line')
        for n in FOUR:
            require((c/'XTSAVE'/n.split('/')[-1]).read_bytes() == before[n], 'Saved copy differs: '+n)
        # Declining, end of input and a second installation must change nothing.
        r = b.run(c, ['C:\\WINXT\\FIXXT.EXE UNDO C:\\WINDOWS < C:\\N.TXT', 'COMMAND /C C:\\SETUPXT.BAT'])
        require('Nothing was changed' in r[0][1] and 'already saved' in r[1][1], 'Decline or repeat install:\n'+r[0][1]+r[1][1])
        require(snapshot(c, *FOUR) == after, 'Declined undo or repeat install changed files')
        for n in FOUR:
            require((c/'XTSAVE'/n.split('/')[-1]).read_bytes() == before[n], 'Repeat install replaced the saved copy')
        r = b.run(c, ['C:\\WINXT\\FIXXT.EXE UNDO C:\\WINDOWS < C:\\Y.TXT', 'COMMAND /C C:\\STARTXT.BAT',
                      'C:\\WINXT\\FIXXT.EXE UNDO C:\\WINDOWS < C:\\Y.TXT'])
        require(r[0][0] and 'previous Windows settings are back' in r[0][1] and
                'saved display is a Tandy mode' in r[0][1], 'Undo:\n'+r[0][1])
        require(snapshot(c, *FOUR) == before, 'Undo is not byte-exact')
        require((c/'XTSAVE/SYSTEM.XT').exists() and not list((c/'WINDOWS').rglob('SIMPLE.*')), 'Undo left staging files')
        require(STARTED not in r[1][1] and 'Startup refused' in r[1][1], 'STARTXT ran after undo:\n'+r[1][1])
        r = b.run(c, ['COMMAND /C C:\\SETUPXT.BAT'])
        require(STARTED in r[0][1], 'Reinstall after undo failed:\n'+r[0][1][-900:])

    def damaged_record():
        # A record cut short by a power failure must not pass for a real copy.
        for n, data in (('empty', b''), ('cut', b'WINDOWS XT ORIGINAL SETTINGS 1\r\nC:\\WIN')):
            c = install(n, ini=TANDY_INI)
            (c/'XTSAVE').mkdir()
            (c/'XTSAVE/SAVED.OK').write_bytes(data)
            before = snapshot(c, *FOUR)
            r = b.run(c, ['COMMAND /C C:\\SETUPXT.BAT', 'COMMAND /C C:\\UNDOXT.BAT'])
            require('not a usable copy' in r[0][1] and STARTED not in r[0][1], r[0][1])
            require('cannot be used' in r[1][1] and snapshot(c, *FOUR) == before, r[1][1])

    def existing_folder():
        # Without SAVED.OK the folder's contents may be the user's only backup.
        own = {'SYSTEM.INI': b'[boot]\r\nmy=backup\r\n', 'WIN.INI': b'part', 'SETUP.INF': b'mine', 'SOUND.DRV': b'mine'}
        for n, files in (('backup', own), ('oldundo', {'SYSTEM.XT': b'x', 'WIN.XT': b'y'}),
                         ('cutshort', {'SAVED.NEW': b'part'}), ('foreign', {'LETTER.TXT': b'Dear'})):
            c = install(n, ini=TANDY_INI)
            (c/'XTSAVE').mkdir()
            for k, v in files.items():
                (c/'XTSAVE'/k).write_bytes(v)
            before = snapshot(c, *FOUR)
            r = b.run(c, ['COMMAND /C C:\\SETUPXT.BAT', 'COMMAND /C C:\\UNDOXT.BAT'])
            require('already holds files' in r[0][1] and STARTED not in r[0][1], n+':\n'+r[0][1])
            require('no saved settings' in r[1][1] and snapshot(c, *FOUR) == before, n+' changed Windows:\n'+r[1][1])
            require({p.name: p.read_bytes() for p in (c/'XTSAVE').iterdir()} == files, n+': C:\\XTSAVE was changed')
        # The stop's own advice works, and an empty folder is no obstacle.
        for p in (c/'XTSAVE').iterdir():
            p.unlink()
        r = b.run(c, ['COMMAND /C C:\\SETUPXT.BAT'])
        require(STARTED in r[0][1] and (c/'XTSAVE/WIN.INI').read_bytes() == WIN_INI, r[0][1])
        # Hidden files count too.
        c = install('hidden', ini=TANDY_INI)
        (c/'XTSAVE').mkdir()
        (c/'XTSAVE/WIN.INI').write_bytes(b'mine')
        r = b.run(c, ['ATTRIB +H C:\\XTSAVE\\WIN.INI', 'COMMAND /C C:\\SETUPXT.BAT'])
        require('already holds files' in r[1][1] and (c/'XTSAVE/WIN.INI').read_bytes() == b'mine', r[0][1]+r[1][1])

    def interrupted_undo():
        c = install('again', ini=TANDY_INI)
        b.run(c, ['COMMAND /C C:\\SETUPXT.BAT'])
        before = {'SYSTEM.INI': TANDY_INI, 'WIN.INI': WIN_INI}
        xt = snapshot(c, *before)
        # State after power was lost between renames of the second file.
        w = c/'WINDOWS'
        (c/'XTSAVE/SYSTEM.XT').write_bytes(xt['SYSTEM.INI'])
        (c/'XTSAVE/WIN.XT').write_bytes(xt['WIN.INI'])
        (w/'SYSTEM.INI').write_bytes(TANDY_INI)
        (w/'SIMPLE.JRN').write_bytes(b'TINYXT1 WIN.INI 1\r\n')
        (w/'WIN.INI').rename(w/'SIMPLE.OLD')
        (w/'SIMPLE.NEW').write_bytes(WIN_INI)
        r = b.run(c, ['C:\\WINXT\\FIXXT.EXE UNDO C:\\WINDOWS < C:\\Y.TXT'])
        require(r[0][0] and snapshot(c, *before) == before, 'Resumed undo:\n'+r[0][1])
        require((c/'XTSAVE/SYSTEM.XT').read_bytes() == xt['SYSTEM.INI'] and
                (c/'XTSAVE/WIN.XT').read_bytes() == xt['WIN.INI'], 'Resumed undo replaced the Windows XT copies')

    def protected_ini():
        c = install('readonly', ini=TANDY_INI)
        before = snapshot(c, *FOUR)
        r = b.run(c, ['ATTRIB +R C:\\WINDOWS\\WIN.INI', 'COMMAND /C C:\\SETUPXT.BAT', 'ATTRIB -R C:\\WINDOWS\\WIN.INI'])
        require('Protected target' in r[1][1] and STARTED not in r[1][1], r[0][1]+r[1][1])
        require(snapshot(c, *FOUR) == before, 'Files changed although WIN.INI is protected')

    def undo_batch():
        c = install('undobat')
        b.run(c, ['COMMAND /C C:\\SETUPXT.BAT'])
        saved = snapshot(c, *FOUR)
        (c/'XTSAVE/WIN.INI').write_bytes(b'damaged')
        r = b.run(c, ['COMMAND /C C:\\UNDOXT.BAT'])
        require('missing or damaged' in r[0][1] and 'cannot be used' in r[0][1] and 'Undo did not finish' in r[0][1], r[0][1])
        require(snapshot(c, *FOUR) == saved, 'Damaged copy was partly restored')

    def no_copy():
        c = install('nocopy', ini=SYSTEM_INI.replace(b'PROGMAN.EXE', b'TSHELL.EXE'))
        r = b.run(c, ['COMMAND /C C:\\SETUPXT.BAT', 'COMMAND /C C:\\UNDOXT.BAT'])
        require('already installed' in r[0][1] and STARTED in r[0][1], r[0][1])
        require('no saved settings' in r[1][1] and not (c/'XTSAVE').exists(), r[1][1])

    def no_sound():
        c = install('nosound', sound=False)
        b.run(c, ['COMMAND /C C:\\SETUPXT.BAT'])
        require((c/'WINDOWS/SYSTEM/SOUND.DRV').exists() and not (c/'XTSAVE/SOUND.DRV').exists(), 'Unexpected saved sound')
        undo = 'C:\\WINXT\\FIXXT.EXE UNDO C:\\WINDOWS < C:\\%s.TXT'
        ours = (c/'WINDOWS/SYSTEM/SOUND.DRV').read_bytes()
        r = b.run(c, [undo % 'N'])
        require('Nothing was changed' in r[0][1] and (c/'WINDOWS/SYSTEM/SOUND.DRV').read_bytes() == ours, r[0][1])
        r = b.run(c, [undo % 'Y', undo % 'Y'])
        require(r[0][0] and 'SOUND.DRV is removed' in r[0][1] and r[1][0] and 'SOUND.DRV' not in r[1][1], r[0][1]+r[1][1])
        require((c/'WINDOWS/SYSTEM.INI').read_bytes() == SYSTEM_INI and
                not (c/'WINDOWS/SYSTEM/SOUND.DRV').exists(), 'Undo left the added SOUND.DRV')
        # A driver somebody else installed later is not ours to delete.
        r = b.run(c, ['COMMAND /C C:\\SETUPXT.BAT'])
        require(STARTED in r[0][1] and (c/'WINDOWS/SYSTEM/SOUND.DRV').read_bytes() == ours, r[0][1])
        (c/'WINDOWS/SYSTEM/SOUND.DRV').write_bytes(b.oldsound)
        r = b.run(c, [undo % 'Y'])
        require(r[0][0] and 'not the file we added' in r[0][1] and
                (c/'WINDOWS/SYSTEM/SOUND.DRV').read_bytes() == b.oldsound, r[0][1])

    def stock_display():
        c = install('stock')
        r = b.run(c, ['COMMAND /C C:\\SETUPXT.BAT'])
        require(STARTED in r[0][1] and (c/'WINDOWS/WIN.INI').read_bytes() == WIN_INI, 'Stock CGA route:\n'+r[0][1])
        r = b.run(c, ['C:\\WINXT\\FIXXT.EXE UNDO C:\\WINDOWS < C:\\Y.TXT'])
        require(r[0][0] and 'WIN /R' in r[0][1] and (c/'WINDOWS/SYSTEM.INI').read_bytes() == SYSTEM_INI, r[0][1])

    def wrong_directory():
        c = b.drive('wrongdir')
        shutil.copytree(c/'WINDOWS', c/'WIN30')
        r = b.run(c, ['C:\\INSTALL\\SETUP.EXE UPDATE C:\\WIN30 /PREP', 'C:\\INSTALL\\SETUP.EXE UPDATE c:\\windows\\ /PREP'])
        require(not r[0][0] and 'only updates Windows in C:\\WINDOWS' in r[0][1], r[0][1])
        require(r[1][0] and '143 verified files' in r[1][1], r[1][1][-600:])

    def full_disk():
        c = b.drive('fulldisk')
        r = b.run(c, ['C:\\INSTALL\\SETUP.EXE UPDATE C:\\WINDOWS /PREP'], free=2)
        require(not r[0][0] and 'Not enough free space on C:' in r[0][1], r[0][1][-600:])
        require(not (c/'WINXT').exists() and not (c/'STARTXT.BAT').exists(), 'Files written on a full disk')

    def long_owned_line():
        c = install('longline', ini=TANDY_INI, win=WIN_INI.replace(b'load=C:\\APPS\\KEEP.EXE', b'load=C:\\A\\'+b'k'*600))
        r = b.run(c, ['COMMAND /C C:\\SETUPXT.BAT'])
        require('line in this INI file is too long' in r[0][1] and 'WIN.INI' in r[0][1] and STARTED not in r[0][1], r[0][1])
        require(snapshot(c, *FOUR)['SYSTEM.INI'] == TANDY_INI, 'SYSTEM.INI was switched before the stop')
        r = b.run(c, ['C:\\WINXT\\FIXXT.EXE UNDO C:\\WINDOWS < C:\\Y.TXT'])
        require(r[0][0] and (c/'WINDOWS/SYSTEM.INI').read_bytes() == TANDY_INI, 'Undo after a stopped install:\n'+r[0][1])

    def startup_lines():
        # 330 bytes overran a 300-byte buffer in the preceding installer.
        for size, fits in ((240, True), (330, False), (490, False)):
            run = b' '.join(b'C:\\APPS\\TOOL%02d.EXE' % i for i in range(40))[:size]
            win = WIN_INI.replace(b'run=C:\\APPS\\ALSO.EXE', b'run='+run)
            c = install('run%d' % size, ini=TANDY_INI, win=win)
            r = b.run(c, ['COMMAND /C C:\\SETUPXT.BAT'])
            now = snapshot(c, *FOUR)
            if fits:
                require(STARTED in r[0][1] and b'run='+run+b' C:\\WINXT\\WXTWHL.EXE\r\n' in now['WIN.INI'], r[0][1])
            else:
                require('line in this INI file is too long' in r[0][1] and STARTED not in r[0][1], r[0][1])
                require((now['SYSTEM.INI'], now['WIN.INI']) == (TANDY_INI, win), 'Stopped after changing an INI file')

    def launchers():
        c = install('launch', ini=TANDY_INI)
        b.run(c, ['COMMAND /C C:\\SETUPXT.BAT'])
        # A pending journal stops the helper step, after a good reservation.
        (c/'WINDOWS/SIMPLE.JRN').write_bytes(b'TINYXT1 WIN.INI 1\r\n')
        r = b.run(c, ['CD \\WINXT\r\nCOMMAND /C DISPWIN.BAT'])
        text = r[0][1]
        require('Display support is not ready' in text and 'Video reservation failed' not in text, text)
        (c/'WINDOWS/SIMPLE.JRN').unlink()
        r = b.run(c, ['COMMAND /C C:\\STARTXT.BAT', 'CD \\WINXT\r\nCOMMAND /C DISPWIN.BAT'], machine='cga')
        require('Windows was not started. Read the RESERVE message' in r[0][1] and STARTED not in r[0][1], r[0][1])
        require('Video reservation failed' in r[1][1] and STARTED not in r[1][1], r[1][1])

    return [full_undo, damaged_record, existing_folder, interrupted_undo, protected_ini, undo_batch, no_copy, no_sound,
            stock_display, wrong_directory, full_disk,
            long_owned_line, startup_lines, launchers]


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--packet', type=Path, required=True, help='output directory of EXR4.PY pack or of EXAPPS.PY')
    p.add_argument('--watcom', type=Path, required=True, help='Open Watcom 1.9 for Linux')
    p.add_argument('--lock', type=Path, required=True, help='shared emulator lock file')
    p.add_argument('--out', type=Path, required=True, help='fresh work directory')
    p.add_argument('--dosbox', default=shutil.which('dosbox-x'))
    p.add_argument('--wait', type=int, default=0, help='seconds to wait for a busy emulator lock (default 0)')
    p.add_argument('--only', help='run one named case')
    a = p.parse_args()
    a.packet, a.watcom, a.lock, a.out = (x.resolve() for x in (a.packet, a.watcom, a.lock, a.out))
    bad = 0
    for case in tests(Bench(a)):
        if a.only and a.only != case.__name__:
            continue
        try:
            case()
            print('PASS', case.__name__, flush=True)
        except AssertionError as e:
            bad += 1
            print('FAIL', case.__name__, e, flush=True)
    print('Synthetic DOS file-handling checks only; Windows, drivers and hardware were not run.')
    return bad != 0


if __name__ == '__main__':
    raise SystemExit(main())
