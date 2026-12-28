"""Build the next EX/HX package with only the qualified Cube renderer changed.

Supply the already-qualified R4 output (including its native source staging),
the new MSC6 CUBE.EXE, and native Open Watcom. Published R4 stays unchanged.
"""
import argparse
import hashlib
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import zipfile
import zlib

R4_SHA = 'a921df067caa2842682108ff54ed292d4203455fcd4afea29b11766d387ece0b'
PACKET = 'WXTEXCUB.ZIP'
CUBE = 'WINXT/CUBE.EXE'
FIX = 'WINXT/FIXXT.EXE'
SETUP = 'SETUP.EXE'


def require(ok, message):
    if not ok:
        raise ValueError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def read_zip(path):
    with zipfile.ZipFile(path, 'r') as z:
        names = z.namelist()
        require(len(names) == len(set(names)) and z.testzip() is None,
                'Corrupt/duplicate archive member')
        return {n: z.read(n) for n in names}


def text_write(path, s):
    path.write_bytes(s.replace('\r\n', '\n').replace('\n', '\r\n').encode('ascii'))


def replace_size(path, n, old, new):
    s = path.read_text(encoding='ascii')
    s, count = re.subn(r'(,"' + re.escape(n) + r'",)' +
                       str(old) + r'UL(,0\})',
                       lambda m: m[1] + str(new) + 'UL' + m[2], s)
    require(count == 2, 'Original Setup copy rows changed for ' + n)
    text_write(path, s)


def pin_row(name, data):
    return '{"%s","%s",%dUL,0,0x%08xUL}' % (
        name, sha(data), len(data), zlib.crc32(data) & 0xffffffff)


def replace_pin(path, n, old, new):
    text = path.read_text(encoding='ascii')
    before = pin_row(n, old)
    require(text.count(before) == 1, 'Original Setup pin changed for ' + n)
    text_write(path, text.replace(before, pin_row(n, new)))


def fix_size(path, old, new):
    s = path.read_text(encoding='ascii')
    m = re.search(r'static const char \*names\[\]=\{(.*?)\};', s)
    sizes = re.search(r'static unsigned long sizes\[\]=\{(.*?)\};', s)
    require(m and sizes, 'R4 FIXXT inventory not found')
    names = re.findall(r'"([A-Z0-9.]+)"', m[1])
    v = sizes[1].split(',')
    require(len(names)==len(v) and names.count('CUBE.EXE')==1,
            'Malformed R4 FIXXT inventory')
    k = names.index('CUBE.EXE')
    require(v[k] == str(old) + 'UL', 'R4 Cube size changed')
    v[k] = str(new) + 'UL'
    text_write(path, s[:sizes.start(1)] + ','.join(v) + s[sizes.end(1):])


def check_cube(data):
    require(len(data) >= 64 and data[:2] == b'MZ', 'Not an MZ executable')
    ne = struct.unpack_from('<I', data, 0x3c)[0]
    require(ne + 64 <= len(data) and data[ne:ne+2] == b'NE',
            'Not a Windows NE application')
    require(not struct.unpack_from('<H', data, ne+12)[0] & 8 and
            struct.unpack_from('<H', data, ne+0x3e)[0] == 0x300,
            'Cube must support Windows 3.0 real mode')


def compile_one(source, out, original, cube, watcom):
    out.mkdir()
    for p in source.iterdir():
        if p.suffix.upper() in ('.C', '.H', '.ASM'):
            shutil.copyfile(p, out/p.name)
    table, pin, fix = (out/'SETFILES.H', out/'SETPINS.H', out/'FIXXT.C')
    replace_size(table, 'CUBE.EXE', len(original[CUBE]), len(cube))
    replace_pin(pin, 'CUBE.EXE', original[CUBE], cube)
    fix_size(fix, len(original[CUBE]), len(cube))
    cc = watcom/'binnt/wcl.exe'
    require(cc.is_file(), 'Native Windows Open Watcom required')
    env = dict(os.environ, WATCOM=str(watcom), INCLUDE=str(watcom/'h'))
    env['PATH'] = str(cc.parent) + os.pathsep + env.get('PATH', '')
    def run(name, opts):
        subprocess.run([str(cc), '-zq', '-bt=dos', '-0', '-os', *opts,
                        '-fe='+name+'.EXE', name+'.C'], cwd=out, env=env, check=True)
    run('FIXXT', ['-ms', '-k8192'])
    fixed = (out/'FIXXT.EXE').read_bytes()
    replace_size(table, 'FIXXT.EXE', len(original[FIX]), len(fixed))
    replace_pin(pin, 'FIXXT.EXE', original[FIX], fixed)
    run('SETUP', ['-ml', '-zc'])
    require(fixed.startswith(b'MZ') and (out/'SETUP.EXE').read_bytes().startswith(b'MZ'),
            'Installer executable build failed')


def build(r4, cube_path, out, watcom):
    r4, cube_path, out, watcom = [p.resolve() for p in (r4,cube_path,out,watcom)]
    require(not out.exists(), 'Fresh output required')
    archive = r4/'WXTEXR4.ZIP'
    require(sha(archive.read_bytes()) == R4_SHA, 'Not exact released R4 archive')
    original = read_zip(archive)
    cube = cube_path.read_bytes()
    check_cube(cube)
    require(cube != original[CUBE], 'Cube is identical to R4')
    out.mkdir()
    compile_one(r4/'native', out/'native', original, cube, watcom)
    compile_one(r4/'native', out/'repeat', original, cube, watcom)
    for name in ('FIXXT.EXE', 'SETUP.EXE', 'SETPINS.H', 'SETFILES.H', 'FIXXT.C'):
        require((out/'native'/name).read_bytes() ==
                (out/'repeat'/name).read_bytes(), 'Rebuild mismatch: ' + name)
    body = dict(original)
    body[CUBE] = cube
    body[FIX] = (out/'native/FIXXT.EXE').read_bytes()
    body[SETUP] = (out/'native/SETUP.EXE').read_bytes()
    changed = {n for n in body if body[n] != original[n]}
    require(changed == {CUBE,FIX,SETUP}, 'Unexpected package changes')
    for n, data in body.items():
        require(all(re.fullmatch(r'[A-Z0-9_]{1,8}(\.[A-Z0-9]{1,3})?', part)
                    for part in n.split('/')), 'Non-DOS path: ' + n)
        target = out/'expanded'/n
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)
    with zipfile.ZipFile(out/PACKET, 'w', compression=zipfile.ZIP_STORED) as z:
        for n, data in sorted(body.items()):
            item = zipfile.ZipInfo(n, (1980, 1, 1, 0, 0, 0))
            item.create_system = 0
            item.external_attr = 32
            z.writestr(item, data)
    require(read_zip(out/PACKET) == body, 'Package readback failed')
    require(sha(archive.read_bytes()) == R4_SHA, 'R4 input unexpectedly changed')
    print('PASS: only Cube and its two installer binaries changed; exact rebuild/readback.')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('r4', 'cube', 'out', 'watcom'):
        p.add_argument('--'+name, required=True, type=Path)
    a = p.parse_args()
    build(a.r4, a.cube, a.out, a.watcom)
