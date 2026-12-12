"""Stage complete owned scratch composition without a registered caller."""
from pathlib import Path
import sys

FROZEN=('    test style,1\n    jnz eh_fixed_inquiry\n    xor ax,ax\n    jmp enable_done\n',
        '    xor ax,ax\n    jmp control_done\n    les di,input\n',
        '    mov ax,style\n    call eh_fixed_output\ncEnd\n',
        'eh_fixed_scanlist proc near\n',
        'eh_fixed_solid proc near\n',
        'eh_fixed_solid endp\n',
        'shadow_device BITMAP <0,320,200,80,4,1,0,16000,0,0,0,0,0,0>')


def transform(raw,code):
    if b'\n' in raw.replace(b'\r\n',b''):
        raise ValueError('unknown DOS source endings')
    s=raw.decode('latin1').replace('\r\n','\n')
    if not all(s.count(n)==1 for n in FROZEN):
        raise ValueError('unknown fixed gate or detached helper')
    if (code.count('eh_fixed_multi proc near')!=1 or code.count('eh_fixed_multi endp')!=1 or
        code.count('call eh_fixed_scanlist')!=1 or code.count('call eh_fixed_solid')!=1):
        raise ValueError('unknown composition')
    out=s.replace(FROZEN[5],FROZEN[5]+'\n'+code+'\n')
    if out.count('eh_fixed_multi')!=2:
        raise ValueError('composition must remain detached')
    return out.replace('\n','\r\n').encode('latin1')


if __name__=='__main__':
    given,dest=map(Path,sys.argv[1:])
    inc=Path(__file__).with_name('EHMULTI.INC').read_text('ascii')
    with dest.open('xb') as f:
        f.write(transform(given.read_bytes(),inc))
