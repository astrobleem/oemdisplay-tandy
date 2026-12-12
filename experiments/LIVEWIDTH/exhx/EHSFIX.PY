"""Assemble a detached fixed scan verifier without invoking a writer."""
from pathlib import Path
import argparse

FROZEN=('    test style,1\n    jnz eh_fixed_inquiry\n    xor ax,ax\n    jmp enable_done\n',
        '    xor ax,ax\n    jmp control_done\n    les di,input\n',
        '    mov ax,style\n    call eh_fixed_output\ncEnd\n',
        'eh_fixed_output endp\n',
        'shadow_device BITMAP <0,320,200,80,4,1,0,16000,0,0,0,0,0,0>')
ABI=('\tles\tbx,lp_points',
     '\tlea\tax,[bx][size PTTYPE]',
     '\tmov\tax,es:[bx].ycoord',
     'comp_interval\tproc near\n\tlds\tsi,lp_points',
     '\tlodsw',
     '\tsub\tbx,dx',
     '\terrnz\txcoord')


def transform(ts,renderer,code):
    if b'\n' in ts.replace(b'\r\n',b''):
        raise ValueError('unexpected target newlines')
    text=ts.decode('latin1').replace('\r\n','\n')
    scan=renderer.decode('latin1').replace('\r\n','\n')
    if any(text.count(i)!=1 for i in FROZEN):
        raise ValueError('not a disabled fixed TOutput candidate')
    if not all(x in scan for x in ABI) or '\terrnz\tycoord-xcoord-2' not in scan:
        raise ValueError('unrecognized packed DDK scan ABI')
    if code.count('eh_fixed_scanlist proc near')!=1 or code.count('eh_fixed_scanlist endp')!=1:
        raise ValueError('wrong detached scan verifier')
    text=text.replace(FROZEN[3],FROZEN[3]+'\n'+code+'\n')
    if text.count('eh_fixed_scanlist')!=2:
        raise ValueError('scan verifier must not be invoked by an entry point')
    return text.replace('\n','\r\n').encode('latin1')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('source','scanline_asm','output'):
        p.add_argument(n,type=Path)
    a=p.parse_args()
    src=Path(__file__).with_name('EHSCAN.INC').read_text('ascii')
    built=transform(a.source.read_bytes(),a.scanline_asm.read_bytes(),src)
    with a.output.open('xb') as f:
        f.write(built)
