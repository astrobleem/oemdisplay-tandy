"""Assemble a detached positive solid-span primitive, never dispatch it."""
from pathlib import Path
import sys

FROZEN=('    test style,1\n    jnz eh_fixed_inquiry\n    xor ax,ax\n    jmp enable_done\n',
        '    xor ax,ax\n    jmp control_done\n    les di,input\n',
        '    mov ax,style\n    call eh_fixed_output\ncEnd\n',
        'eh_fixed_scanlist endp\n',
        'shadow_device BITMAP <0,320,200,80,4,1,0,16000,0,0,0,0,0,0>',
        '    mov dx,320\n    mul dx\n    mov si,ax\n',
        '    mov ah,[si]\n    mov bl,[si+80]\n    mov bh,[si+160]\n    mov dh,[si+240]\n')


def transform(raw,code):
    if b'\n' in raw.replace(b'\r\n',b''):
        raise ValueError('unknown DOS source endings')
    s=raw.decode('latin1').replace('\r\n','\n')
    if not all(s.count(n)==1 for n in FROZEN):
        raise ValueError('unknown fixed driver geometry or active gate')
    if code.count('eh_fixed_solid proc near')!=1 or code.count('eh_fixed_solid endp')!=1:
        raise ValueError('expected detached scratch writer')
    out=s.replace(FROZEN[3],FROZEN[3]+'\n'+code+'\n')
    if out.count('eh_fixed_solid')!=2:
        raise ValueError('scratch writer must remain detached')
    return out.replace('\n','\r\n').encode('latin1')


if __name__=='__main__':
    given,dest=map(Path,sys.argv[1:])
    inc=Path(__file__).with_name('EHSOLID.INC').read_text('ascii')
    with dest.open('xb') as f:
        f.write(transform(given.read_bytes(),inc))
