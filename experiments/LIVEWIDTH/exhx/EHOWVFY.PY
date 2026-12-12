"""Check Win16 caller ABI, exact existing helper bytes and stock guest receipts."""
from pathlib import Path
import re
import struct
import sys

work,prev=map(Path,sys.argv[1:])
exe=(work/'build'/'EHOWNED.EXE').read_bytes()
def w(p):
    return struct.unpack_from('<H',exe,p)[0]
if exe[:2]!=b'MZ':
    raise ValueError('not MZ')
ne=struct.unpack_from('<I',exe,0x3c)[0]
assert exe[ne:ne+2]==b'NE'
nmod=w(ne+0x1e)
mr=ne+w(ne+0x28)
im=ne+w(ne+0x2a)
imports=set()
for i in range(nmod):
    o=im+w(mr+2*i)
    imports.add(exe[o+1:o+1+exe[o]])
assert nmod==2 and imports=={b'KERNEL',b'USER'}
probe=prev/'probe'
l=(probe/'EHMULTR.LST').read_text(encoding='latin1')
def loc(text,name,what):
    return int(re.search(r'^ ([0-9A-F]{4})[^\n]*eh_fixed_'+name+' '+what+r'\s*$',text,re.M)[1],16)
a=loc(l,'scanlist','proc near')-0x100
b=loc(l,'multi','endp')-0x100
assert b-a==440 and exe.count((probe/'EHMULTR.COM').read_bytes()[a:b])==1
bridge=(work/'build'/'EHOWABI.LST').read_text(encoding='latin1')
for pattern in (r'C5 76 04\s+lds si,\[bp\+4\]',
                r'8B 4E 08\s+mov cx,\[bp\+8\]',
                r'8B 56 0A\s+mov dx,\[bp\+10\]',
                r'8B 46 0C\s+mov ax,\[bp\+12\]',
                r'8E 46 0E\s+mov es,\[bp\+14\]',
                r'E8 [0-9A-F]{4} R\s+call eh_fixed_multi'):
    assert re.search(pattern,bridge)
c=(work/'C')
assert (c/'EHOWNED.EXE').read_bytes()==exe
assert not (c/'DENY.OK').exists()
assert (c/'RETURN.OK').read_text().strip()=='DOS_RETURN'
names='''REAL_WIN3 OWNED_LOCKED_DISJOINT GOOD_CALL GOOD_IMAGE_AND_CANARIES
GOOD_INPUT_UNTOUCHED LATE_LAST_REFUSED LATE_IMAGE_UNTOUCHED LATE_INPUT_UNTOUCHED
SHORT_ABI_REFUSED SHORT_IMAGE_UNTOUCHED CLOSED_SCOPE_REFUSED CLOSED_IMAGE_UNTOUCHED
LIST_FREED SCRATCH_FREED PASS'''.split()
assert (c/'EHOWNED.LOG').read_text().splitlines()==[n+'=1' for n in names]
assert 'EHOWNED LINK PASS' in (work/'build'/'BUILD.LOG').read_text()
print('PASS: stock Win3 real-mode owned-ABI checks, exact 440 helper bytes, only KERNEL/USER imports, DOS_RETURN.')
