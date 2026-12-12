"""Verify supported guards in the actual period build and standalone DOS run."""
from pathlib import Path
from importlib.machinery import SourceFileLoader
import re
import sys

w,prev=map(Path,sys.argv[1:])
src=Path(__file__).resolve().parent
p=SourceFileLoader('ehdfix',str(src/'EHDFIX.PY')).load_module()
prior=(prev/'renderer'/'SDIB88.ASM').read_bytes()
ts=(prev/'renderer'/'EGA'/'TSOFT.ASM').read_bytes()
helper=(src/'EHDCLIP.INC').read_text('ascii')
assert ts==(w/'renderer'/'EGA'/'TSOFT.ASM').read_bytes()
new=p.fixed(prior,ts,helper)
assert new==(w/'renderer'/'SDIB88.ASM').read_bytes()
assert new==(w/'FIXDIB.ASM').read_bytes()
for n in (p.R,p.B,p.W,*p.SAFE):
    a=n.replace('\n','\r\n').encode('latin1')
    try:
        p.fixed(prior.replace(a,b'\r\n',1),ts,helper)
    except ValueError:
        pass
    else:
        raise AssertionError('unexpected wide renderer input accepted')
for n in (p.INACTIVE,p.CTL):
    a=n.replace('\n','\r\n').encode('latin1')
    try:
        p.fixed(prior,ts.replace(a,b'\r\n',1),helper)
    except ValueError:
        pass
    else:
        raise AssertionError('unguarded Enable or Control accepted')
for n in p.SAFE[:-1]:
    a=n.replace('\n','\r\n').encode('latin1')
    assert new.count(a)==prior.count(a)==1
r=w/'renderer'/'EGA'
h=w/'probe'
assert re.search(r'0 Severe\s+Errors',(r/'EHDFIX.LOG').read_text())
assert re.search(r'0 Severe\s+Errors',(h/'BUILD.LOG').read_text())
obj=(r/'SDIB88.OBJ').read_bytes()
lst=(r/'SDIB88.LST').read_text(encoding='latin1')
probe=(h/'EHDTEST.LST').read_text(encoding='latin1')

def boundary(t,s,how):
    return int(re.search(rf'^ ([0-9A-F]{{4}})[^\n]+eh_dib_{s} {how}$',t,re.M)[1],16)

a=boundary(probe,'right','proc near')-0x100
b=boundary(probe,'row','endp')-0x100
assert b-a==45 and obj.count((h/'EHDTEST.COM').read_bytes()[a:b])==1
row=boundary(lst,'row','proc near')
for name in ('right','bottom'):
    offset=boundary(lst,name,'proc near')
    assert re.search(rf'E8 {offset:04X} R\s+call eh_dib_{name}',lst)
matches=list(re.finditer(rf'E8 {row:04X} R\s+call eh_dib_row',lst))
assert len(matches)==2
for m in matches:
    lane=lst[m.end():lst.index('cCall BitBlt',m.end())]
    assert 'sd_branch jc,sd_rows_done' in lane
    assert len(lane)<700
    assert re.search(r'72 02\s+1\s+jc',lane)
    assert re.search(r'(?:E9 [0-9A-F]{4} R|EB [0-9A-F]{2} 90)\s+1\s+jmp sd_rows_done',lane)
assert (h/'RESULT.TXT').read_text().strip()=='EHDCLIP PASS 128000 checks + 15 edges'
assert (h/'RETURN.OK').read_text().strip()=='DOS_EXIT_0'
print('PASS: fixed SDIB source guards, two real writer branches, exact 45-byte helper, 128000 native checks + 15 boundary inputs.')
