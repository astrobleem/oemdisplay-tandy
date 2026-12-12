"""Verify emitted descriptors, inactive entry gates and exact DOS probe bytes."""
from pathlib import Path
from importlib.machinery import SourceFileLoader
import re
import struct
import sys

work, prior=map(Path,sys.argv[1:])
source=Path(__file__).resolve().parent
fix=SourceFileLoader('eh_cfix',str(source/'EHCFIX.PY')).load_module()
old=prior.read_bytes()
span=(source/'EHXSPAN.INC').read_text('ascii')
renderer=work/'renderer'/'EGA'
probe=work/'probe'
assert fix.fix(old,span)==(renderer/'TSOFT.ASM').read_bytes()
assert fix.fix(old,span)==(work/'FIXPDEV.ASM').read_bytes()
for needle in (*fix.STABLE, fix.FULL_S, fix.FULL_P):
    target=needle.replace('\n','\r\n').encode('latin1')
    assert old.count(target)==1
    try:
        fix.fix(old.replace(target,b'\r\n'),span)
    except ValueError:
        pass
    else:
        raise AssertionError('altered fixed source accepted: '+needle)
lst=(renderer/'TSOFT.LST').read_text(encoding='latin1')
assert re.search(r'0 Severe\s+Errors',(renderer/'EHCFIX.LOG').read_text())
assert re.search(r'0 Severe\s+Errors',(probe/'BUILD.LOG').read_text())
assert re.search(r'37 Warning Errors',(renderer/'EHCFIX.LOG').read_text())
obj=(renderer/'TSOFT.OBJ').read_bytes()
# By gdidefs.inc BITMAP fields, not display pixel bytes:
# type / w / h / per-plane pitch / planes / bits / ptr / pitch*height
for typ,label in ((0,'shadow_device'),(1,'physical_device')):
    chunk=struct.pack('<HHHHBBII',typ,320,200,80,4,1,0,16000)+bytes(14)
    lines=lst.splitlines()
    matches=[i for i,line in enumerate(lines) if label+' BITMAP' in line]
    assert len(matches)==1
    i=matches[0]
    pos=None
    got=bytearray()
    for line in lines[i:i+28]:
        m=re.match(r'^ ([0-9A-F]{4}) +([0-9A-F]{2,8})(?:\t| )',line)
        if not m:
            continue
        addr=int(m[1],16)
        part=bytes.fromhex(m[2])
        if pos is None:
            pos=addr
        assert addr==pos+len(got)
        got.extend(part)
        if len(got)>=32:
            break
    assert bytes(got)==chunk
for pattern in (r'0140 00C8 0001 0004\s*\n',r'0000\s+FA00\[\s*shadow_bits db 64000',
                r'0000\s+4600\[\s*shadow_tail db 17920',
                r'F7 46 12 0001\s+test style,1'):
    assert re.search(pattern,lst)
guard=lst[lst.index('test style,1'):lst.index('eh_fixed_inquiry:')]
assert re.search(r'33 C0\s+xor ax,ax\s*\n\s*[0-9A-F]{4} +E9 013C R\s+jmp enable_done',guard)
assert re.search(r'013C\s+enable_done:',lst)
ctrl=lst[lst.index('cProc TControl,'):lst.index('control_done:')+len('control_done:')]
assert re.search(r'33 C0\s+xor ax,ax\s*\n\s*[0-9A-F]{4} +E9 0110 R\s+jmp control_done',ctrl)
assert re.search(r'0110\s+control_done:',ctrl)
d=(probe/'EHXTEST.LST').read_text(encoding='latin1')
def bounds(text):
    a=re.search(r'^ ([0-9A-F]{4})[^\n]+eh_fixed_span proc near$', text,re.M)
    b=re.search(r'^ ([0-9A-F]{4})[^\n]+eh_fixed_span endp$', text,re.M)
    return int(a[1],16),int(b[1],16)
a,b=bounds(d)
c,e=bounds(lst)
assert b-a==e-c==47 and a>=0x100
routine=(probe/'EHXTEST.COM').read_bytes()[a-0x100:b-0x100]
assert len(routine)==47 and obj.count(routine)==1
assert (probe/'RESULT.TXT').read_text().strip()=='EHXSPAN PASS 8000 groups + 200 clipped rows + 11 edges'
assert (probe/'RETURN.OK').read_text().strip()=='DOS_EXIT_0'
print('PASS: both 32-byte descriptors, unchanged banks/stride, activation rejected, exact 47-byte helper, native 8211 checks.')
