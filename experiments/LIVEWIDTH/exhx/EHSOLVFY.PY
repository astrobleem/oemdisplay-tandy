"""Validate period object effects and the actual byte-identical DOS test."""
from pathlib import Path
from importlib.machinery import SourceFileLoader
import re
import sys

work,prev=map(Path,sys.argv[1:])
src=Path(__file__).resolve().parent
p=SourceFileLoader('ehsolfix',str(src/'EHSOLFIX.PY')).load_module()
prior=(prev/'renderer'/'EGA'/'TSOFT.ASM').read_bytes()
helper=(src/'EHSOLID.INC').read_text('ascii')
e=work/'mod'; q=work/'probe'
got=p.transform(prior,helper)
assert got==(e/'TSOFT.ASM').read_bytes()
assert got.replace(('\n'+helper+'\n').replace('\n','\r\n').encode('latin1'),b'',1)==prior
for n in p.FROZEN:
    k=n.replace('\n','\r\n').encode('latin1')
    try:
        p.transform(prior.replace(k,b'\r\n',1),helper)
    except ValueError:
        continue
    raise AssertionError('changed profile accepted')
assert '-ro\nmount R' in (work/'run.conf').read_text()
for receipt in ((e/'EHSOLFIX.LOG').read_text(), (q/'BUILD.LOG').read_text()):
    assert re.search(r'0 Severe\s+Errors',receipt)
l=(e/'TSOFT.LST').read_text(encoding='latin1')
test=(q/'EHSOLTES.LST').read_text(encoding='latin1')
def loc(t,v):
    return int(re.search(r'^ ([0-9A-F]{4})[^\n]*eh_fixed_solid '+v+r'\s*$',t,re.M)[1],16)
a=loc(test,'proc near')-0x100; b=loc(test,'endp')-0x100
first=loc(l,'proc near'); last=loc(l,'endp')
body=(q/'EHSOLTES.COM').read_bytes()[a:b]
assert b-a==last-first==228
assert 'call eh_fixed_solid' not in l and 'call eh_fixed_output' in l
j=re.search(r'^ ([0-9A-F]{4}) +E9 ([0-9A-F]{4}) R\s+jmp eh_solid_done$',l,re.M)
jmp,done=(int(x,16) for x in j.groups())
assert first<jmp<done<last and re.search(rf'^ {done:04X}\s+eh_solid_done:$',l,re.M)
assert sum(' R' in line for line in l[l.index('eh_fixed_solid proc near'):l.index('eh_fixed_solid endp')].splitlines())==1
data=(e/'TSOFT.OBJ').read_bytes()
pos=0
found=0
while pos<len(data):
    typ=data[pos]
    n=int.from_bytes(data[pos+1:pos+3],'little')
    rec=data[pos+3:pos+n+2]
    pos+=3+n
    if typ!=0xa0 or rec[0]!=1:
        continue
    start=int.from_bytes(rec[1:3],'little')
    if not start<=first<last<=start+len(rec)-3:
        continue
    code=bytearray(rec[3+first-start:3+last-start])
    offset=jmp+1-start
    k=jmp+1-first
    assert code[k-1:k+2]==b'\xe9\0\0'
    assert data[pos]==0x9c
    size=int.from_bytes(data[pos+1:pos+3],'little')
    fixups=data[pos+3:pos+size+2]
    marker=bytes((0x84+(offset>>8),offset&0xff,0,1,1))+done.to_bytes(2,'little')
    assert fixups.count(marker)==1
    code[k:k+2]=(done-(jmp+3)).to_bytes(2,'little',signed=True)
    assert code==body
    found+=1
assert found==1 and pos==len(data)
assert (q/'RESULT.TXT').read_text().strip()=='EHSOLID PASS 31 cases, all bytes and both canaries'
assert (q/'RETURN.OK').read_text().strip()=='DOS_EXIT_0'
print('PASS: uncalled helper, exact 228 bytes after one verified local fixup, 31 full scratch/canary tests.')
