#!/usr/bin/env python3
"""Check that consumer driver ZIPs are complete and usable from DOS.

For each ZIP: every file an OEMSETUP.INF takes from its own disk is in the same
folder; each display line's font metrics exist in the three font sections; batch
files are CRLF, end with a newline and have every GOTO target, distinct within
DOS's eight significant characters; names fit 8.3; and Windows programs, drivers
and fonts do not ask for a Windows version above 3.00. A display title over
47 characters is a NOTE, not a failure.

  python3 -B tools/HOSTCHK/PACKCHK.PY ZIP [ZIP ...]
  python3 -B tools/HOSTCHK/PACKCHK.PY --self-test
Exit: 0 all checks passed, 1 a problem was found. Nothing is installed or run.
"""
import io
import re
import struct
import sys
import zipfile
from pathlib import Path

NAME = re.compile(r"[A-Z0-9_\-~$#@!%&'(){}^]{1,8}(\.[A-Z0-9_\-~$#@!%&'(){}^]{1,3})?$")
FONTS = ('sysfonts', 'fixedfonts', 'oemfonts')


def sections(text):
    out, name = {}, None
    for line in text.replace('\r', '').split('\n'):
        line = line.split(';', 1)[0].strip()
        if line.startswith('[') and ']' in line:
            name = line[1:line.index(']')].strip().lower()
            out.setdefault(name, [])
        elif line and name is not None:
            out[name].append(line)
    return out


def check_inf(name, data, here, notes):
    inf = sections(data.decode('ascii', 'replace'))
    own = {m[1].lower() for line in inf.get('disks', []) for m in [re.match(r'(\w+)\s*=.*,\s*OEMSETUP\.INF\s*$', line, re.I)] if m}
    if not own:
        yield f'{name}: no [disks] entry for its own folder'
    for section, lines in inf.items():
        for line in lines:
            for disk, leaf in re.findall(r'(?<![\w"])(\w+):([\w$~\-]+(?:\.\w+)?)', re.sub(r'"[^"]*"', '""', line)):
                if disk.lower() in own and leaf.upper() not in here:
                    yield f'{name}: [{section}] needs {leaf.upper()}, which is not in the folder'
    have = {s: {m for line in inf.get(s, []) for m in re.findall(r'"(\d+,\d+,\d+)"', line)} for s in FONTS}
    for line in inf.get('display', []):
        title = re.search(r'"([^"]*)"', line)
        if title and len(title[1]) > 47:
            notes.append(f'{name}: "{title[1]}" is {len(title[1])} characters; the Windows 3.0 DDK sample allows 47')
        for metric in re.findall(r'"(\d+,\d+,\d+)"', line):
            for s in FONTS:
                if inf.get(s) and metric not in have[s]:
                    yield f'{name}: display metrics {metric} have no font in [{s}]'


def check_bat(name, data):
    if not data.endswith(b'\n') or data.count(b'\n') != data.count(b'\r\n'):
        yield f'{name}: batch file is not complete CRLF text'
    text = data.decode('ascii', 'replace').replace('\r', '')
    labels = [m.upper()[:8] for m in re.findall(r'(?m)^\s*:(\w+)', text)]
    for label in sorted({x for x in labels if labels.count(x) > 1}):
        yield f'{name}: label {label} is not unique in eight characters'
    for target in re.findall(r'(?im)\bGOTO\s+:?(\w+)', text):
        if target.upper()[:8] not in labels:
            yield f'{name}: GOTO {target} has no label'


def check_ne(name, data):
    if data[:2] != b'MZ' or len(data) < 64:
        return
    at = struct.unpack_from('<I', data, 60)[0]
    if data[at:at+2] == b'NE' and len(data) >= at+64 and data[at+54] == 2:
        minor, major = data[at+62], data[at+63]
        if (major, minor) > (3, 0):
            yield f'{name}: asks for Windows {major}.{minor:02d}'


def check(label, raw):
    problems, notes = [], []
    with zipfile.ZipFile(io.BytesIO(raw)) as z:
        bad = z.testzip()
        if bad:
            return [f'{label}: damaged member {bad}'], [], 0
        body = {n: z.read(n) for n in z.namelist() if not n.endswith('/')}
    for name, data in sorted(body.items()):
        folder, leaf = name.rpartition('/')[::2]
        here = {n.rpartition('/')[2].upper() for n in body if n.rpartition('/')[0] == folder}
        if not all(NAME.match(part.upper()) for part in name.split('/')):
            problems.append(f'{name}: not an 8.3 name')
        upper = leaf.upper()
        if upper == 'OEMSETUP.INF':
            problems += check_inf(name, data, here, notes)
        elif upper.endswith('.BAT'):
            problems += check_bat(name, data)
        elif upper.endswith(('.EXE', '.DLL', '.DRV', '.FON')):
            problems += check_ne(name, data)
    return [f'{label}: {p}' for p in problems], [f'NOTE {label}: {n}' for n in notes], len(body)


def self_test():
    ne = bytearray(b'MZ'+b'\0'*58+struct.pack('<I', 64)+b'NE'+b'\0'*62)
    ne[64+54], ne[64+62], ne[64+63] = 2, 10, 3
    good_inf = (b'[disks]\r\n1 = .,"Kit",OEMSETUP.INF\r\n[display]\r\na = 1:A.DRV,"A","1,2,3",2:CGA.GR2\r\n'
                b'[sysfonts]\r\n1:S.FON,"S","1,2,3"\r\n')
    def pack(files):
        out = io.BytesIO()
        with zipfile.ZipFile(out, 'w') as z:
            for n, b in files.items():
                z.writestr(n, b)
        return out.getvalue()
    good = {'K/OEMSETUP.INF': good_inf, 'K/A.DRV': b'', 'K/S.FON': b'', 'K/GO.BAT': b'GOTO END\r\n:END\r\n'}
    cases = [('complete', {}, None), ('missing driver', {'K/A.DRV': None}, 'needs A.DRV'),
             ('metrics', {'K/OEMSETUP.INF': good_inf.replace(b'"S","1,2,3"', b'"S","9,9,9"')}, 'no font in'),
             ('LF batch', {'K/GO.BAT': b'GOTO END\n:END\n'}, 'CRLF'), ('lost label', {'K/GO.BAT': b'GOTO OUT\r\n'}, 'no label'),
             ('twin labels', {'K/GO.BAT': b':RESERVED1\r\n:RESERVED2\r\n'}, 'not unique'),
             ('long name', {'K/LONGFILENAME.TXT': b''}, '8.3'), ('Windows 3.1', {'K/B.EXE': bytes(ne)}, 'Windows 3.10')]
    for title, change, want in cases:
        files = {n: b for n, b in {**good, **change}.items() if b is not None}
        found = check('case', pack(files))[0]
        if bool(found) != bool(want) or (want and not any(want in f for f in found)):
            raise SystemExit(f'PACKCHK self-test FAIL: {title}: {found}')
    print(f'PACKCHK self-test PASS: {len(cases)} cases')


def main(args):
    if args == ['--self-test']:
        self_test()
        return 0
    if not args or any(a.startswith('-') for a in args):
        print(__doc__)
        return 2
    failed = 0
    for name in args:
        problems, notes, count = check(Path(name).name, Path(name).read_bytes())
        print(*notes, sep='\n', end='\n' if notes else '')
        failed += bool(problems)
        print(*problems, sep='\n') if problems else print(f'PASS {name}: {count} files')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
