"""Exercise the guarded source and check the actual period MASM listing."""
import re
import sys
from pathlib import Path
from importlib.machinery import SourceFileLoader

root=Path(sys.argv[1])
overlay=SourceFileLoader("ehcold", str(Path(__file__).with_name("EHCOLD.PY"))).load_module()
full=root/'staged'/'renderer'/'EGA'
fixed=root/'fixed'/'EGA'
raw=(full/'TSOFT.ASM').read_bytes()
assert overlay.variant(raw,False)==raw
assert overlay.variant(raw,True)==(fixed/'TSOFT.ASM').read_bytes()
for needle in (overlay.GEOMETRY, overlay.OLD_ENABLE, *overlay.STABLE):
    data=needle.replace('\n','\r\n').encode('latin1')
    assert raw.count(data)==1
    altered=raw.replace(data,b'\r\n',1)
    for choice in (False,True):
        try:
            overlay.variant(altered,choice)
        except ValueError:
            pass
        else:
            raise AssertionError('unexpected source shape accepted')
for p in (full,fixed):
    receipt=(p/'EHCOLD.LOG').read_text(encoding='latin1')
    assert re.search(r'^\s*0 Severe\s+Errors',receipt,re.M)
    assert re.search(r'^\s*37 Warning Errors',receipt,re.M)
    assert (p/'TSOFT.OBJ').stat().st_size>10000
    listing=(p/'TSOFT.LST').read_text(encoding='latin1')
    assert re.search(r'0000\s+FA00\[\s*shadow_bits db 64000',listing)
    assert re.search(r'0000\s+4600\[\s*shadow_tail db 17920',listing)
    assert re.search(r'SCREEN_W_BYTES [^\n]*NUMBER\s+0050\s+Global',listing)
a=(full/'TSOFT.LST').read_text(encoding='latin1')
b=(fixed/'TSOFT.LST').read_text(encoding='latin1')
assert re.search(r'0280 0100 0001 0004\s*\n',a)
assert re.search(r'0140 00C8 0001 0004\s*\n',b)
assert re.search(r'0030 +FFFF 0050 0000 0000\s+dw -1,80',b)
# Inspect real listing coordinates/relocation targets, not guessed jump lengths.
m=re.search(r'(\w{4}) +F7 46 12 0001\s+test style,1\s*\n'
 r' (\w{4}) +75 (\w{2})\s+jnz eh_fixed_inquiry\s*\n'
 r' (\w{4}) +33 C0\s+xor ax,ax\s*\n'
 r' (\w{4}) +E9 (\w{4}) R\s+jmp enable_done\s*\n'
 r' (\w{4})\s+eh_fixed_inquiry:',b)
assert m
test,short,disp,deny,jmp,return_addr,enter=[int(s,16) for s in m.groups()]
assert test+5==short and short+2==deny and deny+2==jmp and jmp+3==enter
assert short+2+disp==enter
e=b[b.index('eh_fixed_inquiry:'):b.index('enable_device:')]
assert re.search(r'BE 0020 R\s+mov si,offset info_table',e)
assert re.search(r'B9 006E\s+mov cx,size GDIINFO',e)
assert re.search(r'F3/ A4\s+rep movsb',e)
assert re.search(r'B8 006E\s+mov ax,size GDIINFO',e)
assert re.search(rf'E9 {return_addr:04X} R\s+jmp enable_done',e)
assert re.search(rf'{return_addr:04X}\s+enable_done:',b)
control=b[b.index('cProc TControl,'):b.index('control_done:')+len('control_done:')]
m=re.search(r'(\w{4}) +33 C0\s+xor ax,ax\s*\n'
 r' (\w{4}) +E9 (\w{4}) R\s+jmp control_done\s*\n'
 r' (\w{4}) +C4 7E 0A\s+les di,input',control)
assert m
zero,jmp,return_addr,unreachable=[int(s,16) for s in m.groups()]
assert zero+2==jmp and jmp+3==unreachable
assert re.search(rf'{return_addr:04X}\s+control_done:',control)
print('PASS: both assembled; canonical full unchanged; 20 disturbed-input refusals; fixed inquiry 320x200, activation and Control denied before writes; backing and pitch unchanged.')
