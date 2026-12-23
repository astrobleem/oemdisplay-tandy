"""Stage the next EX/HX full packet without modifying accepted source or media."""
from pathlib import Path
import argparse
import hashlib
import re
import runpy
import shutil
import struct
import zipfile
import zlib

HERE = Path(__file__).resolve().parent
BASE = HERE / 'BIN/WINXT.ZIP'
BASE_SHA = '66cc8ab2a5a6061e4f55931d5123a010d427afc34a419dc5b9d3d3d2aef3cefa'
# Pin the six qualified binaries, not whichever build happens to be on disk.
DRIVERS = {'TANDY88.DRV': (59424, 0xe1befab3), 'TNDY160.DRV': (59184, 0x3bb8a5b6),
           'TNDY3204.DRV': (58784, 0xfad554b6), 'TNDY6404.DRV': (57936, 0xb9c62331),
           'TNDY6402.DRV': (57744, 0xb0d960fb), 'HPXY.DRV': (62432, 0x8307e74b)}
SETUP_GRABBER = 'CGA.GR2'
DEFAULT_FONT = 'WINXT/XTESYS.FON'
# NE FON resource number, height, M advance, W advance for each shipped System strike.
SYSTEM_STRIKES = {'WINXT/XTCFIX.FON': (27, 8, 8, 8), 'WINXT/XTCSYS.FON': (27, 8, 9, 9),
                  'WINXT/XTEFIX.FON': (28, 10, 8, 8), DEFAULT_FONT: (28, 12, 9, 9),
                  'WINXT/XTTSYS.FON': (27, 8, 8, 8)}
PACKET = 'WXTEXRC.ZIP'


def require(ok, msg):
    if not ok:
        raise ValueError(msg)


def once(s, source, updated):
    require(s.count(source) == 1, 'Native source anchor changed: ' + source)
    return s.replace(source, updated)


def edit(file, fn):
    text = file.read_bytes().decode('ascii').replace('\r\n', '\n')
    file.write_bytes(fn(text).replace('\n', '\r\n').encode('ascii'))


def baseline():
    require(hashlib.sha256(BASE.read_bytes()).hexdigest() == BASE_SHA, 'Accepted WXTF1107 differs')
    with zipfile.ZipFile(BASE) as z:
        require(z.testzip() is None, 'Accepted archive CRC differs')
        return {n: z.read(n) for n in z.namelist()}


def crc(b):
    return zlib.crc32(b)


def bindings(native, body):
    pinrow = runpy.run_path(str(HERE/'PREPARE.PY'))['pinrow']
    (native/'SETPINS.H').write_bytes(('static struct pin pins[]={\r\n' +
        ''.join(pinrow(n[6:].replace('/', '\\'), b) + '\r\n'
                for n, b in sorted(body.items()) if n.startswith('WINXT/')) + '};\r\n').encode('ascii'))
    immutable = HERE/'NATIVE/SETFILES.H'
    source = immutable.read_text()
    # FAT volume labels are not ordinary DOS files. Some old host extracts
    # exposed them as zero-byte pseudo-files, which real disks cannot supply.
    markers = tuple(f'WIN30DIS.K{i:02d}' for i in range(1, 5))
    for name in markers:
        source = once(source, '{"W30\\\\' + name + '","' + name + '",0UL,1},\n', '')
    for name in (*DRIVERS, 'HPXY.INF', 'FIXXT.EXE'):
        sz = len(body['WINXT/'+name])
        source, count = re.subn(r'(,"'+re.escape(name)+r'",)\d+UL(,0\})',
                                lambda m: m[1]+str(sz)+'UL'+m[2], source)
        require(count > 0, 'Missing compiled packet size for '+name)
    source, count = re.subn(r'(,"CGA\.GR2",2104UL,)0(\},)', r'\g<1>1\2', source)
    require(count == 3, 'Expected all three legacy grabber routes')
    (native/'SETFILES.H').write_bytes(source.replace('\n','\r\n').encode('ascii'))
    inputs = (HERE/'NATIVE/SETINPUT.H').read_text()
    for name in markers:
        inputs = once(inputs, ' 0x00000000UL, /* W30\\\\' + name + ' */\n', '')
    # Adjust only FRESH: UPDATE already excludes every W30 source file.
    setup = native/'SETUP.C'
    if '#define FRESH_COUNT 433' in setup.read_text():
        edit(setup, lambda s: once(s, '#define FRESH_COUNT 433', '#define FRESH_COUNT 429'))
    else:
        require(setup.read_text().count('#define FRESH_COUNT 429') == 1,
                'Fresh output count does not match the 4 removed pseudo-files')
    inputs, count = re.subn(r'0x00000000UL(, /\* [^\n]*\\\\CGA\.GR2 \*/)',
                            r'0x3c3033a4UL\1', inputs)
    require(count == 3, 'Expected exact owner-media grabber CRC rows')
    (native/'SETINPUT.H').write_bytes(inputs.replace('\n','\r\n').encode('ascii'))


def fixxt(s, drivers):
    m = re.search(r'static const char \*names\[\]=\{(.*?)\};', s)
    names = re.findall(r'"([A-Z0-9.]+)"', m[1])
    m = re.search(r'static unsigned long sizes\[\]=\{(.*?)\};', s)
    old = m[1]
    sizes = old.split(',')
    require(len(names)==len(sizes)==53, 'Finisher driver table changed')
    for name, data in drivers.items():
        sizes[names.index(name)] = f'{len(data)}UL'
    s = once(s, old, ','.join(sizes))
    b = drivers['TANDY88.DRV']
    s = once(s, '#define FIXED_BYTES 58880UL', f'#define FIXED_BYTES {len(b)}UL')
    s = once(s, '#define FIXED_CRC 0x2a824fe4UL', f'#define FIXED_CRC 0x{crc(b):08x}UL')
    for n in ('TNDY160.DRV','TNDY3204.DRV','TNDY6404.DRV','TNDY6402.DRV'):
        pattern = r'(!stricmp\(names\[i\],"'+re.escape(n)+r'"\)&&!pinned_file\(p,)\d+UL,0x[0-9a-f]+UL\)'
        b = drivers[n]
        s, count = re.subn(pattern, lambda m:m[1]+f'{len(b)}UL,0x{crc(b):08x}UL)', s)
        require(count == 1, 'Finisher fixed profile identity anchor differs: '+n)
    return s


def prep(s):
    s = once(s, ' * including the supplied CGA grabber is included in the packet.',
             ' * includes only the project grabber. The stock CGA grabber comes from Windows.')
    s = once(s, '  stop("Required Windows 3.0 input missing or different.",name);',
             '''  if(!strcmp(name,"CGA.GR2"))
   stop("Missing original Windows 3.0 CGA.GR2. Restore it with your original Setup media (Disk 3), then rerun. No files were prepared.",name);
  stop("Required Windows 3.0 input missing or different.",name);''')
    # The disk-set markers are recognized media files with an exact size of zero.
    # Keep unknown names distinct so only actual markers can finish gathering.
    s = once(s, ' return 0;\n}\nstatic int cached',
             ' return 0xffffffffUL;\n}\nstatic int cached')
    s = once(s, 'if(files[i].kind==1)for(v=0;v<3;v++)',
             'if(files[i].kind==1)for(v=0;v<(files[i].size?3:1);v++)')
    s = once(s, 'for(v=0;v<3;v++){strcpy(leaf,name);',
             'for(v=0;v<(size?3:1);v++){strcpy(leaf,name);')
    s = once(s, 'for(i=0;i<root_count;i++)for(v=0;v<3;v++)',
             'for(i=0;i<root_count;i++)for(v=0;v<(size?3:1);v++)')
    match = 'n=fread(h,1,14,f);if(fseek(f,0L,SEEK_END)||(size=ftell(f))<0||ferror(f)||fclose(f))stop("Cannot measure input.",path);'
    s = once(s, match, match + '\n if(!want)return size==0;')
    s = once(s, '(want=expected_media(entry.name))==0)',
             '(want=expected_media(entry.name))==0xffffffffUL||(!want&&entry.size!=0))')
    # Validate on the existing owned-input path before creating/replacing output.
    # Reuse the loader buffer; critical(WIN.CNF) immediately replaces it.
    return once(s, ' critical("WIN.CNF",3456U,CNF_SHA,cnf_bytes,loader);',
        ' critical("CGA.GR2",2104U,CGA_SHA,cnf_bytes,path);\n'
        ' critical("WIN.CNF",3456U,CNF_SHA,cnf_bytes,loader);')


def archive_bytes(file):
    with zipfile.ZipFile(file) as z:
        require(z.testzip() is None, 'Invalid release ZIP')
        return {n:z.read(n) for n in z.namelist()}


def system_audit(body, old_font):
    inspect = runpy.run_path(str(HERE.parent/'XTFONTS/INSPECT.PY'))
    observed = {}
    for name, data in body.items():
        require(old_font not in data, 'Obsolete wide-M/W font remains embedded in '+name)
        require(not (name.lower().endswith(('.zip','.cab','.7z','.arc')) or
                     data.startswith(b'PK\x03\x04')), 'Unexpected nested archive: '+name)
        if not name.upper().endswith('.FON'):
            continue
        for entry in inspect['resources'](data)[1]:
            kind, resource, unused, base, size = entry
            if kind != 0x8008:
                continue
            length = inspect['dword'](data, base+2)
            require(length <= size, 'Font resource exceeds NE section: '+name)
            raw = data[base:base+length]
            h = inspect['fontinfo'](raw)
            if h['face'].casefold() != 'system':
                continue
            require(name not in observed and h['first'] <= ord('M') <= ord('W') <= h['last'],
                    'Ambiguous/missing System strike glyphs: '+name)
            advances = tuple(struct.unpack_from('<H',raw,118+4*(c-h['first']))[0]
                             for c in (ord('M'),ord('W')))
            observed[name] = (resource&0x7fff,h['height'],*advances)
    require(observed == SYSTEM_STRIKES, 'Shipped System strike contract differs: '+str(observed))


def audit(out):
    system_audit(archive_bytes(out/PACKET), baseline()[DEFAULT_FONT])
    print('All five shipped System strikes verified; no obsolete wide-M/W copy anywhere in the ZIP.')


def stage(out, source):
    require(not out.exists(), 'Fresh private build directory required')
    body = baseline()
    native = out/'native'
    shutil.copytree(HERE/'NATIVE', native)
    drivers = {name:(source/name).read_bytes() for name in DRIVERS}
    for name, b in drivers.items():
        require((len(b), crc(b)) == DRIVERS[name] and b[:2] == b'MZ', 'Not a selected EX driver: '+name)
        ne = int.from_bytes(b[0x3c:0x40],'little')
        require(b[ne:ne+2]==b'NE', 'Invalid driver format: '+name)
        body['WINXT/'+name] = b
    previous_font = body[DEFAULT_FONT]
    require((len(previous_font), crc(previous_font)) == (5680, 0xb7e664b6),
            'Original fixed 320x200 System font differs')
    corrected_font = runpy.run_path(str(HERE.parent/'XTFONTS/XTEMW.PY'))['narrow'](previous_font)
    body[DEFAULT_FONT] = corrected_font
    edit(native/'FONTID.H', lambda s: once(s,
        '{"XTESYS.FON",5680UL,0xb7e664b6UL,0x00000000UL,0x00000000UL},',
        '{"XTESYS.FON",5680UL,0x%08xUL,0xb7e664b6UL,0x00000000UL},' % crc(corrected_font)))
    old = body.pop('WINXT/CGA.GR2')
    system_audit(body, previous_font)
    require(len(old) == 2104 and crc(old) == 0x3c3033a4, 'Unexpected legacy grabber')
    body['WINXT/HPXY.INF'] = once(body['WINXT/HPXY.INF'].decode('ascii'),
                                   'a:CGA.GR2,','a:TANDYGR.GR2,').encode('ascii')
    body['README.TXT'] = once(body['README.TXT'].decode('ascii'),
         'Fonts, grabber and logos are included. Original Windows/DOS are required.',
         'Fonts, the Tandy grabber and logos are included. Original DOS and Windows\r\n'
         'are required. Full Setup reads Microsoft CGA.GR2 from your owned Windows\r\n'
         'files; the packet does not distribute it. For UPDATE use a Windows\r\n'
         'installation with its original CGA grabber (Disk 3).').encode('ascii')
    body['README.TXT'] = once(body['README.TXT'].decode('ascii'),
        'Fresh 320x200 16-color Setup continues to use the unchanged XTE fonts.',
        'Fixed 320x200 sixteen-color Setup uses the proportional XTE System font\r\n'
        'with narrow M/W. Updates replace only the recognized previous XTESYS;\r\n'
        'custom fonts and other display profiles are not changed.').encode('ascii')
    edit(native/'FIXXT.C', lambda s:fixxt(s,drivers))
    b = drivers['HPXY.DRV']
    edit(native/'HPXYID.H', lambda s:once(once(s,'HPXY_BYTES 62272UL',f'HPXY_BYTES {len(b)}UL'),
                                          'HPXY_CRC 0x4eb1119eUL',f'HPXY_CRC 0x{crc(b):08x}UL'))
    edit(native/'XRPREP.C', prep)
    bindings(native,body)
    expanded = out/'expanded'
    for name,b in body.items():
        p = expanded/name
        p.parent.mkdir(parents=True,exist_ok=True)
        p.write_bytes(b)


def bind(out):
    native, expanded = out/'native', out/'expanded'
    f = (native/'FIXXT.EXE').read_bytes()
    require(f[:2] == b'MZ', 'First-party FIXXT not built')
    (expanded/'WINXT/FIXXT.EXE').write_bytes(f)
    body = {p.relative_to(expanded).as_posix():p.read_bytes() for p in expanded.rglob('*') if p.is_file()}
    bindings(native,body)


def pack(out):
    native, expanded = out/'native', out/'expanded'
    f = (native/'SETUP.EXE').read_bytes()
    require(f[:2] == b'MZ', 'First-party SETUP not built')
    (expanded/'SETUP.EXE').write_bytes(f)
    body = {p.relative_to(expanded).as_posix():p.read_bytes() for p in expanded.rglob('*') if p.is_file()}
    expected = baseline()
    system_audit(body, expected[DEFAULT_FONT])
    require(set(body) == set(expected)-{'WINXT/CGA.GR2'}, 'Unexpected full packet inventory')
    changed = {k for k in body if body[k]!=expected[k]}
    allowed = {'README.TXT','WINXT/HPXY.INF','SETUP.EXE','WINXT/FIXXT.EXE',DEFAULT_FONT} | {'WINXT/'+n for n in DRIVERS}
    require(changed == allowed, 'Scope differs from requested installer and drivers')
    for data in (f,body['WINXT/FIXXT.EXE']):
        require(b'TINYXT_FONT_CORRUPT_' not in data, 'Native fault hook leaked')
    dest = out/PACKET
    require(not dest.exists(), 'Candidate archive already exists')
    with zipfile.ZipFile(dest,'w',compression=zipfile.ZIP_STORED) as z:
        for name,data in sorted(body.items()):
            item = zipfile.ZipInfo(name,(1980,1,1,0,0,0))
            item.create_system = 0
            item.external_attr = 32
            z.writestr(item,data)
    require(archive_bytes(dest) == body, 'Final archive readback differs')
    print(f'{dest}: {dest.stat().st_size:,} bytes, {len(body)} members')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('phase',choices=('stage','bind','pack','audit'))
    p.add_argument('--out',type=Path,required=True)
    p.add_argument('--drivers',type=Path)
    a = p.parse_args()
    if a.phase == 'stage':
        require(a.drivers is not None, 'Supply six qualified driver inputs')
        stage(a.out,a.drivers)
    else:
        globals()[a.phase](a.out)
