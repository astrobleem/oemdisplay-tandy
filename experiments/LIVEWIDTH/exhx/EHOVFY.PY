"""Verify the emit path, preserved guards and actual DOS result."""
from pathlib import Path
from importlib.machinery import SourceFileLoader
import re
import sys

work, prev, defs=map(Path,sys.argv[1:])
src=Path(__file__).resolve().parent
p=SourceFileLoader('ehofix',str(src/'EHOFIX.PY')).load_module()
og=prev/'renderer'
new=work/'renderer'
ap=(og/'EGA'/'TSOFT.ASM').read_bytes()
out=(og/'OUTPUT.ASM').read_bytes()
dw=defs.read_bytes()
gate=(src/'EHOGATE.INC').read_text('ascii')
candidate=p.fixed(ap,out,dw,gate)
assert candidate==(new/'EGA'/'TSOFT.ASM').read_bytes()==(work/'FIXOUT.ASM').read_bytes()
assert (og/'SDIB88.ASM').read_bytes()==(new/'SDIB88.ASM').read_bytes()
assert (new/'OUTPUT.ASM').read_bytes()==out
before=p.normalized(ap)
after=p.normalized(candidate)
def halves(text):
    a=text.index(p.HEAD)
    b=text.index('cProc TPixel,',a)
    return text[:a],text[a:b],text[b:]
oldlead,_,oldtail=halves(before)
lead,whole,tail=halves(after)
assert oldlead==lead and oldtail==tail
assert whole.strip()==(p.HEAD+'cBegin\n    mov ax,style\n    call eh_fixed_output\ncEnd\n\n'+gate).strip()
for bad in p.OLD+p.CHECK:
    pattern=bad.replace('\n','\r\n').encode('latin1')
    if pattern in ap:
        try:
            p.fixed(ap.replace(pattern,b'\r\n'),out,dw,gate)
        except ValueError:
            continue
        raise AssertionError('unexpected wide input accepted')
for corrupt_out,corrupt_defs in ((out.replace(b'OS_POLYLINE',b'UNKNOWN'),dw),
                                 (out,dw.replace(b'OS_BEGINNSCAN',b'UNKNOWN'))):
    try:
        p.fixed(ap,corrupt_out,corrupt_defs,gate)
    except ValueError:
        continue
    raise AssertionError('unknown DDK contract accepted')
e=new/'EGA'; q=work/'probe'
for receipt in ((e/'EHOFIX.LOG').read_text(),(q/'BUILD.LOG').read_text()):
    assert re.search(r'0 Severe\s+Errors',receipt)
l=(e/'TSOFT.LST').read_text(encoding='latin1')
h=(q/'EHOTEST.LST').read_text(encoding='latin1')
def addr(file,label):
    return int(re.search(r'^ ([0-9A-F]{4})[^\n]+?'+label+r'\s*$',file,re.M)[1],16)
a=addr(h,'eh_fixed_output proc near')-0x100
b=addr(h,'eh_fixed_output endp')-0x100
helper=(q/'EHOTEST.COM').read_bytes()[a:b]
assert b-a==17 and (e/'TSOFT.OBJ').read_bytes().count(helper)==1
dest=addr(l,'eh_fixed_output proc near')
assert re.search(rf'E8 {dest:04X} R\s+call eh_fixed_output',l)
space=l[l.index('cProc TOutput,'):l.index('eh_fixed_output proc near')]
assert not re.search(r'(?:cCall Output|map_device|call Flush|les di,)',space)
assert re.search(r'8B 46 1C\s+mov ax,style',space)
assert re.search(r'CA 001C\s+1\s+ret\s+28',space)
assert (q/'RESULT.TXT').read_text().strip()=='EHOUTPUT PASS 65536 style words; two inert markers'
assert (q/'RETURN.OK').read_text().strip()=='DOS_EXIT_0'
print('PASS: exact Output replacement, far 28-byte ABI, matching 17-byte machine code, 65536 native styles.')
