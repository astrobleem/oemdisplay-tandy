"""Remove the ordinary Output writer from the inactive fixed-only candidate."""
from pathlib import Path
import argparse

HEAD='''cProc TOutput,<FAR,PUBLIC,WIN,PASCAL>,<si,di>
    parmD dst
    parmW style
    parmW count
    parmD points
    parmD pen
    parmD brush
    parmD mode
    parmD clip
'''
LOCALS='''    localW dirty
    localW outrows
    localW firstrow
    localW lastrow
'''
CHECK=('    test style,1\n    jnz eh_fixed_inquiry\n    xor ax,ax\n    jmp enable_done\n',
       '    xor ax,ax\n    jmp control_done\n    les di,input\n',
       'shadow_device BITMAP <0,320,200,80,4,1,0,16000,0,0,0,0,0,0>',
       'physical_device BITMAP <1,320,200,80,4,1,0,16000,0,0,0,0,0,0>')
OLD=('    map_device dst,1\n',
     'TOutput_render:\n',
     '    cCall Output,<dst,style,count,points,pen,brush,mode,clip>\n',
     '    call FlushRetainRows\n','    call FlushShadow\n',
     '    cmp style,80\n','    cmp style,81\n')

def normalized(data):
    if b'\n' in data.replace(b'\r\n',b''):
        raise ValueError('expected DOS source')
    return data.decode('latin1').replace('\r\n','\n')


def fixed(ts,ddk,defs,gate):
    s=normalized(ts)
    o=normalized(ddk)
    i=defs.decode('latin1').replace(chr(13)+chr(10),chr(10))
    if any(s.count(a)!=1 for a in CHECK) or s.count(HEAD+LOCALS+'cBegin\n')!=1:
        raise ValueError('not exact supported inactive fixed source')
    if not all(a in o for a in ('cmp\tax,OS_POLYLINE','cmp\tax,OS_SCANLINES',
                                'output_return_error:\n\txor\tax,ax',
                                '\tdec\tax\t','\tret\t28\n')):
        raise ValueError('unknown stock Output return contract')
    if not all(('OS_'+a+'\tequ\t'+b+'\n') in i
               for a,b in (('SCANLINES','4'),('POLYLINE','18'),('BEGINNSCAN','80'),('ENDNSCAN','81'))):
        raise ValueError('unknown DDK style values')
    a=s.index(HEAD)
    b=s.index('\ncEnd\n',a)+len('\ncEnd\n')
    old=s[a:b]
    if not all(old.count(n)==1 for n in OLD):
        raise ValueError('unknown writer or fallback shape')
    if gate.count('eh_fixed_output proc near')!=1 or gate.count('eh_fixed_output endp')!=1:
        raise ValueError('unknown gate integration')
    new=HEAD+'cBegin\n    mov ax,style\n    call eh_fixed_output\ncEnd\n\n'+gate
    return (s[:a]+new+s[b:]).replace('\n','\r\n').encode('latin1')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('source','output_asm','ddk_defs','destination'):
        p.add_argument(n,type=Path)
    a=p.parse_args()
    gate=Path(__file__).with_name('EHOGATE.INC').read_text('ascii')
    data=fixed(a.source.read_bytes(),a.output_asm.read_bytes(),a.ddk_defs.read_bytes(),gate)
    with a.destination.open('xb') as f:
        f.write(data)
