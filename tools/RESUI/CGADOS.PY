"""Run the CGA packet's native SETUP.EXE on synthetic Windows files in DOS.

Compares a new packet with the released one: the seven existing profiles must
give the same INI edits and files, PPC512 must equal profile 100 except for its
driver, and installs made by the two latest public packets must upgrade and
undo. The WINDOWS folder is a small stand-in, so no Microsoft program is run.
This proves installer file handling only, not Windows, drivers or hardware.

  python3 -B tools/RESUI/CGADOS.PY --packet EXPANDED-DIR --lock EMU.LOCK --out FRESH-DIR
"""
from pathlib import Path
import argparse
import importlib.machinery
import shutil
import zipfile

ROOT = Path(__file__).resolve().parents[2]
R = importlib.machinery.SourceFileLoader('r4dos', str(ROOT/'tools/FONTPACK/R4DOS.PY')).load_module()
require = R.require
RELEASED, EARLIER = 'tools/RESUI/BASE/CGA.ZIP', 'downloads/FRESH/CGA.ZIP'
MODES = ('100', 'PAN', '320', '320C', '320L', '640', '640C')
STATE = {'CGACOPY.STA'}  # names its own packet, so it always differs

SYSTEM_INI = (b'[boot]\r\nshell=PROGMAN.EXE\r\ndisplay.drv=cga.drv\r\nsound.drv=sound.drv\r\nfonts.fon=cgasys.fon\r\n'
              b'fixedfon.fon=cgafix.fon\r\noemfonts.fon=cgaoem.fon\r\n286grabber=cga.gr2\r\n\r\n[keyboard]\r\ntype=4\r\n')
WIN_INI = (b'[windows]\r\nload=C:\\APPS\\KEEP.EXE\r\nBorderWidth=3\r\nBeep=yes\r\n\r\n[fonts]\r\n'
           b'Helv 8,10,12=HELVB.FON\r\n\r\n[ports]\r\nCOM1:=9600,n,8,1\r\n')


def members(path):
    with zipfile.ZipFile(path) as z:
        return {n: z.read(n) for n in z.namelist() if n == 'SETUP.EXE' or n.startswith('CGA/')}


class Bench(R.Bench):
    def __init__(self, a):
        self.a, self.out, self.count = a, a.out, 0
        a.out.mkdir(parents=True, exist_ok=False)
        root = a.packet
        new = {p.relative_to(root).as_posix(): p.read_bytes() for p in root.rglob('*') if p.is_file()}
        self.kits = {'NEW': {n: b for n, b in new.items() if n == 'SETUP.EXE' or n.startswith('CGA/')},
                     'REL': members(ROOT/RELEASED), 'OLD': members(ROOT/EARLIER)}
        self.grabber = self.kits['OLD']['CGA/CGAGRAB.GR2']

    def drive(self, name, windows=('WINDOWS',), win=WIN_INI):
        c = self.out/name/'C'
        for kit, body in self.kits.items():
            for n, b in body.items():
                p = c/kit/n
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_bytes(b)
        for w in windows:
            (c/w/'SYSTEM').mkdir(parents=True)
            for n, b in (('WIN.COM', b'STAND-IN'), ('SYSTEM.INI', SYSTEM_INI), ('WIN.INI', win),
                         ('SYSTEM/CGA.GR2', self.grabber), ('SYSTEM/CGA.DRV', b'STAND-IN STOCK DRIVER')):
                (c/w/n).write_bytes(b)
        return c


def tree(c, w='WINDOWS'):
    return {p.relative_to(c/w).as_posix().upper(): p.read_bytes() for p in (c/w).rglob('*') if p.is_file()}


def ok(result, what):
    require(result[0] and 'installed. Start Windows' in result[1], what+':\n'+result[1][-700:])


def tests(b):
    live = b.kits['NEW']['CGA/CGALIVE.DRV']

    def existing_profiles():
        c = b.drive('modes', ['%s%d' % (k, i) for i in range(len(MODES)) for k in 'RN'])
        commands = [f'C:\\{kit}\\SETUP.EXE C:\\{kit[0]}{i} {m}' for i, m in enumerate(MODES) for kit in ('REL', 'NEW')]
        for command, r in zip(commands, b.run(c, commands, seconds=280)):
            ok(r, command)
        for i, m in enumerate(MODES):
            old, new = tree(c, 'R%d' % i), tree(c, 'N%d' % i)
            require(new.pop('SYSTEM/CGALIVE.DRV') == live, 'PPC512 driver not installed')
            require(set(old) == set(new), m+': different files installed')
            changed = {n for n in old if old[n].replace(b'\\R%d\\' % i, b'\\N%d\\' % i) != new[n]}
            require(changed == STATE, f'{m}: behavior changed in {sorted(changed-STATE)}')

    def ppc512():
        c = b.drive('ppc', ['W100', 'WPPC'])
        before = tree(c, 'WPPC')
        r = b.run(c, ['C:\\NEW\\SETUP.EXE C:\\W100 100', 'C:\\NEW\\SETUP.EXE C:\\WPPC PPC512'])
        ok(r[0], '100')
        ok(r[1], 'PPC512')
        base, ppc = tree(c, 'W100'), tree(c, 'WPPC')
        require(b'display.drv=CGALIVE.DRV\r\n' in ppc['SYSTEM.INI'] and b'CGA100.DRV' not in ppc['SYSTEM.INI'], 'Wrong driver selected')
        require(ppc['SYSTEM/CGALIVE.DRV'] == live, 'Installed driver differs')
        # The copy record lists every packet file, so there the driver names stay.
        differ = {n for n in base if base[n].replace(b'W100', b'WPPC').replace(
            b'CGA100.DRV', b'CGA100.DRV' if n in STATE else b'CGALIVE.DRV') != ppc.get(n)}
        require(set(base) == set(ppc) and not differ, 'PPC512 differs from 100 in '+str(sorted(differ)))
        # Back to the snow-protected profile, to PPC512 again, then undo.
        r = b.run(c, ['C:\\NEW\\SETUP.EXE C:\\WPPC 100', 'COPY C:\\WPPC\\SYSTEM.INI C:\\MID.INI',
                      'C:\\NEW\\SETUP.EXE C:\\WPPC ppc512', 'C:\\NEW\\SETUP.EXE UNDO C:\\WPPC'])
        ok(r[0], 'PPC512 to 100')
        ok(r[2], '100 to PPC512')
        require(b'display.drv=CGA100.DRV\r\n' in (c/'MID.INI').read_bytes(), 'Return to 100 failed')
        require(r[3][0] and tree(c, 'WPPC') == before, 'Undo is not byte-exact:\n'+r[3][1])

    def menu():
        c = b.drive('menu', ['W7', 'W3', 'WX'])
        for n, text in (('K7', b'8\r\n7\r\n'), ('K3', b'3\r\n'), ('KX', b'\r\n')):
            (c/(n+'.TXT')).write_bytes(text)
        before = tree(c, 'WX')
        r = b.run(c, [f'C:\\NEW\\SETUP.EXE C:\\W{k} < C:\\K{k}.TXT' for k in '73X'])
        require('7  Amstrad PPC512' in r[0][1] and all(len(x) < 80 for x in r[2][1].split('\n')), r[2][1])
        require(b'display.drv=CGALIVE.DRV' in tree(c, 'W7')['SYSTEM.INI'], r[0][1])
        require(b'display.drv=CGA32C.DRV' in tree(c, 'W3')['SYSTEM.INI'], r[1][1])
        require('no files changed' in r[2][1] and tree(c, 'WX') == before, r[2][1])

    def upgrades():
        c = b.drive('upgrade', ['WREL', 'WOLD', 'WGAP'])
        before = tree(c, 'WREL')
        r = b.run(c, ['C:\\REL\\SETUP.EXE C:\\WREL 100', 'C:\\OLD\\SETUP.EXE C:\\WOLD 100', 'C:\\OLD\\SETUP.EXE C:\\WGAP 100',
                      'C:\\NEW\\SETUP.EXE C:\\WREL PPC512', 'C:\\NEW\\SETUP.EXE C:\\WOLD PPC512',
                      'C:\\REL\\SETUP.EXE C:\\WGAP 320'], seconds=280)
        for i, what in enumerate(('released 100', 'earlier 100', 'earlier 100', 'released to new', 'earlier to new')):
            ok(r[i], what)
        # Control: the released installer refuses the packet published before it.
        require(not r[5][0] and 'different packet' in r[5][1], 'Control did not refuse:\n'+r[5][1])
        for w in ('WREL', 'WOLD'):
            now = tree(c, w)
            require(b'display.drv=CGALIVE.DRV\r\n' in now['SYSTEM.INI'] and now['SYSTEM/CGALIVE.DRV'] == live, w+' not upgraded')
            for n, data in b.kits['NEW'].items():
                leaf = n.split('/')[-1]
                if 'SYSTEM/'+leaf in now and leaf != 'CGA.GR2':
                    require(now['SYSTEM/'+leaf] == data, f'{w}: old {leaf} remains')
        r = b.run(c, [f'C:\\NEW\\SETUP.EXE UNDO C:\\{w}' for w in ('WREL', 'WOLD')])
        for x, w in zip(r, ('WREL', 'WOLD')):
            require(x[0] and tree(c, w) == before, w+': undo after upgrade is not byte-exact:\n'+x[1])

    def tester_state():
        """Earlier packet, then the A/B kit's driver B chosen in Windows Setup."""
        c = b.drive('tester')
        ok(b.run(c, ['C:\\OLD\\SETUP.EXE C:\\WINDOWS 100'])[0], 'earlier 100')
        ini = c/'WINDOWS/SYSTEM.INI'
        ini.write_bytes(ini.read_bytes().replace(b'display.drv=CGA100.DRV', b'display.drv=CGALIVE.DRV'))
        (c/'WINDOWS/SYSTEM/CGALIVE.DRV').write_bytes(live)
        r = b.run(c, ['C:\\NEW\\SETUP.EXE C:\\WINDOWS PPC512'])
        ok(r[0], 'tester upgrade')
        now = tree(c)
        require(b'display.drv=CGALIVE.DRV\r\n' in now['SYSTEM.INI'] and now['SYSTEM/CGALIVE.DRV'] == live, 'Driver lost')
        r = b.run(c, ['C:\\NEW\\SETUP.EXE UNDO C:\\WINDOWS'])
        require(r[0][0] and tree(c)['SYSTEM/CGALIVE.DRV'] == live, "Undo removed the tester's own driver file:\n"+r[0][1])

    def large_ini():
        c = b.drive('large', win=WIN_INI+b'[MyApp]\r\n'+b''.join(b'Key%04d=%s\r\n' % (i, b'v'*40) for i in range(340)))
        before = tree(c)
        require(17000 < len(before['WIN.INI']) < 18000, 'Fixture size')
        r = b.run(c, ['C:\\NEW\\SETUP.EXE C:\\WINDOWS PPC512', 'C:\\NEW\\SETUP.EXE UNDO C:\\WINDOWS'])
        ok(r[0], 'large WIN.INI')
        require(r[1][0] and tree(c) == before, 'Undo with a large WIN.INI:\n'+r[1][1])

    def damaged_kit():
        c = b.drive('damaged')
        before = tree(c)
        data = bytearray(live)
        data[1955] = 1
        (c/'NEW/CGA/CGALIVE.DRV').write_bytes(data)
        r = b.run(c, ['C:\\NEW\\SETUP.EXE C:\\WINDOWS PPC512'])
        require(not r[0][0] and 'missing/damaged packet file' in r[0][1] and tree(c) == before, r[0][1])

    return [existing_profiles, ppc512, menu, upgrades, tester_state, large_ini, damaged_kit]


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--packet', type=Path, required=True, help='expanded packet folder holding SETUP.EXE and CGA')
    p.add_argument('--lock', type=Path, required=True, help='shared emulator lock file')
    p.add_argument('--out', type=Path, required=True, help='fresh work directory')
    p.add_argument('--dosbox', default=shutil.which('dosbox-x'))
    p.add_argument('--wait', type=int, default=0, help='seconds to wait for a busy emulator lock (default 0)')
    p.add_argument('--only', help='run one named case')
    a = p.parse_args()
    a.packet, a.lock, a.out = (x.resolve() for x in (a.packet, a.lock, a.out))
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
