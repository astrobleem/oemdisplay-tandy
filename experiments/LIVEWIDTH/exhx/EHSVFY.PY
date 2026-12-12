"""Verify compiled detached scan-list geometry and exact DOS helper bytes."""
from pathlib import Path
from importlib.machinery import SourceFileLoader
import re
import sys

work,prev=map(Path,sys.argv[1:])
src=Path(__file__).resolve().parent
p=SourceFileLoader('ehsfix',str(src/'EHSFIX.PY')).load_module()
orig=(prev/'renderer'/'EGA'/'TSOFT.ASM').read_bytes()
ddk=(prev/'renderer'/'SCANLINE.ASM').read_bytes()
helper=(src/'EHSCAN.INC').read_text('ascii')
e=work/'renderer'/'EGA'; q=work/'probe'
got=p.transform(orig,ddk,helper)
assert got==(e/'TSOFT.ASM').read_bytes()==(work/'FIXSCAN.ASM').read_bytes()
for n in ('SDIB88.ASM','SCANLINE.ASM','OUTPUT.ASM'):
    assert (prev/'renderer'/n).read_bytes()==(work/'renderer'/n).read_bytes()
from_dos=got.decode('latin1').replace('\r\n','\n')
prior=orig.decode('latin1').replace('\r\n','\n')
assert from_dos.replace('\n'+helper+'\n','',1)==prior
for key in p.FROZEN:
    bad=key.replace('\n','\r\n').encode('latin1')
    assert bad in orig
    try:
        p.transform(orig.replace(bad,b'\r\n'),ddk,helper)
    except ValueError:
        continue
    raise AssertionError('changed fixed entry accepted')
try:
    p.transform(orig,ddk.replace(b'ycoord-xcoord-2',b'ycoord-xcoord-4'),helper)
except ValueError:
    pass
else:
    raise AssertionError('unexpected interval coordinate packing accepted')
for receipt in ((e/'EHSFIX.LOG').read_text(), (q/'BUILD.LOG').read_text()):
    assert re.search(r'0 Severe\s+Errors',receipt)
l=(e/'TSOFT.LST').read_text(encoding='latin1')
test=(q/'EHSTEST.LST').read_text(encoding='latin1')
def loc(t,v):
    return int(re.search(r'^ ([0-9A-F]{4})[^\n]*eh_fixed_scanlist '+v+r'\s*$',t,re.M)[1],16)
a=loc(test,'proc near')-0x100; b=loc(test,'endp')-0x100
body=(q/'EHSTEST.COM').read_bytes()[a:b]
assert b-a==79 and loc(l,'endp')-loc(l,'proc near')==79
assert (e/'TSOFT.OBJ').read_bytes().count(body)==1
assert 'call eh_fixed_scanlist' not in l and 'call eh_fixed_output' in l
assert (q/'RESULT.TXT').read_text().strip()=='EHSCAN PASS 128000 interval checks + 12 list cases'
assert (q/'RETURN.OK').read_text().strip()=='DOS_EXIT_0'
print('PASS: detached exact DDK scan ABI check, no write call, matching 79 helper bytes, 128000 checks and 12 list cases.')
