"""Check the native owned-only classifier/writer composition and exact receipt."""
from importlib.machinery import SourceFileLoader
from pathlib import Path
import re
import sys

work,assembler_proof=map(Path,sys.argv[1:])
source=Path(__file__).resolve().parent
ne=SourceFileLoader('ehne',str(source/'EHNE.PY')).load_module()
exe=work/'build'/'EHMIXED.EXE'
image=ne.NE(exe)
assert image.field(0x3e)<=0x300 and not image.exports()
expected={
    'KERNEL':{1,3,5,6,7,15,16,17,18,19,20,23,24,30,81,83,86,91,102,115,132,137,178},
    'USER':{5,7,420}}
assert image.imports()=={(name,i) for name,isos in expected.items() for i in isos}
l=(assembler_proof/'probe'/'EHMULTR.LST').read_text(encoding='latin1')
def loc(name,what):
    return int(re.search(r'^ ([0-9A-F]{4})[^\n]*eh_fixed_'+name+' '+what+r'\s*$',l,re.M)[1],16)
a=loc('scanlist','proc near')-0x100
b=loc('multi','endp')-0x100
assert b-a==440 and image.b.count((assembler_proof/'probe'/'EHMULTR.COM').read_bytes()[a:b])==1
c=work/'C'
assert exe.read_bytes()==(c/'EHMIXED.EXE').read_bytes()
assert not (c/'DENY.OK').exists()
assert (c/'RETURN.OK').read_text().strip()=='DOS_RETURN'
names='''REAL_WIN3 ABSENT_SCOPE_BAD_ROLE_NO_CAPTURE OWNED_LOCKED_DISJOINT
VALID_ROLE_TO_SCRATCH VALID_IMAGE_AND_CANARIES VALID_INPUT_UNTOUCHED
POLYLINE_STOPS_BEFORE_CAPTURE BRUSH_STOPS_BEFORE_CAPTURE CLIP_STOPS_BEFORE_CAPTURE
MASKED_ROP_ALIAS_STOPS_BEFORE_CAPTURE HIGH_BKMODE_STOPS_BEFORE_CAPTURE
PEN_STYLE_STOPS_BEFORE_CAPTURE PEN_SIZE_STOPS_BEFORE_CAPTURE MODE_SIZE_STOPS_BEFORE_CAPTURE
VALID_ROLE_LATE_SPAN_REFUSED LATE_IMAGE_UNTOUCHED LATE_INPUT_UNTOUCHED
SHORT_SCOPE_REJECTED_BEFORE_DISPATCH SHORT_IMAGE_UNTOUCHED
CLOSED_SCOPE_REJECTED_BEFORE_DISPATCH CLOSED_IMAGE_UNTOUCHED LIST_FREED SCRATCH_FREED PASS'''.split()
assert len(names)==24
assert (c/'EHMIXED.LOG').read_text().splitlines()==[n+'=1' for n in names]
for name,ordinals in expected.items():
    lib=ne.NE(c/'WINDOWS'/'SYSTEM'/(name+'.EXE'))
    assert ordinals<=lib.exports()
assert 'EHMIXED LINK PASS' in (work/'build'/'BUILD.LOG').read_text()

fixture=(source/'EHMIXED.C').read_text()
calls=fixture[fixture.index('static int invoke('):fixture.index('static void valid_role(')]
expected_flow=['if(!eh_solid_command(role,&ink))','return EH_BAD_ROLE;', 'v=capture(n,bytes);',
               'if(!v)return EH_BAD_SOURCE;', '++dispatches;', 'return eh_win_call(v,n,bytes,']
assert sorted(calls.index(n) for n in expected_flow)==[calls.index(n) for n in expected_flow]
assert fixture.count('eh_win_call(')==2   # one declaration, only this call
assert 'static const WORD FAR *capture(' in fixture
print('PASS: 23 stock Win3 checks; role before capture; exact 440 Win16 helper bytes; no display imports or exports; DOS_RETURN.')
