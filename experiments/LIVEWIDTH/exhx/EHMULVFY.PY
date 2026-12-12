"""Verify native composition bytes, registration absence and DOS receipt."""
from pathlib import Path
from importlib.machinery import SourceFileLoader
import re
import sys

work,parent=map(Path,sys.argv[1:])
src=Path(__file__).resolve().parent
p=SourceFileLoader('ehmulfix',str(src/'EHMULFIX.PY')).load_module()
orig=(parent/'mod'/'TSOFT.ASM').read_bytes()
helper=(src/'EHMULTI.INC').read_text('ascii')
e=work/'mod'; q=work/'probe'
out=p.transform(orig,helper)
assert out==(e/'TSOFT.ASM').read_bytes()
assert out.replace(('\n'+helper+'\n').replace('\n','\r\n').encode('latin1'),b'',1)==orig
assert '-ro\nmount R' in (work/'run.conf').read_text()
for n in p.FROZEN:
    token=n.replace('\n','\r\n').encode('latin1')
    try:
        p.transform(orig.replace(token,b'\r\n',1),helper)
    except ValueError:
        continue
    raise AssertionError('unexpected driver shape accepted')
for receipt in ((e/'EHMULFIX.LOG').read_text(), (q/'BUILD.LOG').read_text()):
    assert re.search(r'0 Severe\s+Errors',receipt)

l=(e/'TSOFT.LST').read_text(encoding='latin1')
t=(q/'EHMULTR.LST').read_text(encoding='latin1')
def loc(text,name,what):
    return int(re.search(r'^ ([0-9A-F]{4})[^\n]*eh_fixed_'+name+' '+what+r'\s*$',text,re.M)[1],16)
a=loc(t,'scanlist','proc near')-0x100
b=loc(t,'multi','endp')-0x100
first=loc(l,'scanlist','proc near')
last=loc(l,'multi','endp')
assert last-first==b-a==440
body=(q/'EHMULTR.COM').read_bytes()[a:b]
assert 'call eh_fixed_multi' not in l
assert 'call eh_fixed_output' in l
slice_text=l[l.index('eh_fixed_scanlist proc near'):l.index('eh_fixed_multi endp')]
reloc=re.findall(r'^ ([0-9A-F]{4}) +(E[89]) ([0-9A-F]{4}) R\s+((?:jmp|call) eh_[a-z_]+)$',slice_text,re.M)
assert [x[3] for x in reloc]==['jmp eh_solid_done','call eh_fixed_scanlist','call eh_fixed_solid']
assert sum(' R' in line for line in slice_text.splitlines())==3
target=[None,loc(l,'scanlist','proc near'),loc(l,'solid','proc near')]
assert re.search(rf'^ {reloc[0][2]}\s+eh_solid_done:$',l,re.M)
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
    assert data[pos]==0x9c
    size=int.from_bytes(data[pos+1:pos+3],'little')
    fixups=data[pos+3:pos+size+2]
    for (jump,op,dest,_),expected in zip(reloc,target):
        jump,dest=int(jump,16),int(dest,16)
        assert expected is None or expected==dest
        off=jump+1-start
        k=jump+1-first
        assert code[k-1:k+2]==bytes((int(op,16),0,0))
        marker=bytes((0x84+(off>>8),off&255,0,1,1))+dest.to_bytes(2,'little')
        assert fixups.count(marker)==1
        code[k:k+2]=(dest-(jump+3)).to_bytes(2,'little',signed=True)
    assert code==body
    found+=1
assert found==1 and pos==len(data)
assert (q/'RESULT.TXT').read_text().strip()=='EHMULTI PASS 23 cases: whole image, input and guards'
assert (q/'RETURN.OK').read_text().strip()=='DOS_EXIT_0'
print('PASS: exact 440 validated 8086 bytes after three verified local fixups, 23 scratch/image/DF cases, no registration.')
