"""Fixed-only SDIB guards; requires the exact canonical wide input."""
from pathlib import Path
import argparse

R='    cmp bx,640\n    jle sd_clip_right\n    mov bx,640\nsd_clip_right:\n'
B='    cmp bx,256\n    jle sd_clip_bottom\n    mov bx,256\nsd_clip_bottom:\n'
W='    cCall BitBlt,<screenDevice,xDst,yDst,rowDevice,xSrc,zeroWord,xCount,oneWord,copyRop,nullPointer,lpDrawMode>\n'
G='    mov ax,xDst\n    mov dx,yDst\n    mov cx,xCount\n    call eh_dib_row\n    sd_branch jc,sd_rows_done\n'
INACTIVE='    test style,1\n    jnz eh_fixed_inquiry\n    xor ax,ax\n    jmp enable_done\n'
CTL='    xor ax,ax\n    jmp control_done\n    les di,input\n'
SAFE=('    mov bx,256\n    cmp ax,8\n    je sd_format\n',
      '    mov ax,256\n    cmp bitCount,8\n    je sd_private_colors\n',
      '    cmp enabled_flag,0\n    sd_require jne\n',
      '    mov word ptr screenDevice,offset shadow_device\n',
      '    call FlushShadow\n',
      'sd_multiply_pitch endp\n\nsEnd Code\nend\n')


def dos(raw):
    if b'\n' in raw.replace(b'\r\n',b''):
        raise ValueError('unexpected line endings')
    return raw.decode('latin1').replace('\r\n','\n')


def fixed(raw,ts,helpers):
    s=dos(raw)
    t=dos(ts)
    if (t.count(INACTIVE)!=1 or t.count(CTL)!=1 or
        t.count('shadow_device BITMAP <0,320,200,80,4,1,0,16000,0,0,0,0,0,0>')!=1 or
        t.count('physical_device BITMAP <1,320,200,80,4,1,0,16000,0,0,0,0,0,0>')!=1):
        raise ValueError('not an inactive qualified fixed-descriptor fixture')
    if s.count(W)!=2 or s.count('cCall BitBlt')!=2:
        raise ValueError('unproved screen write sites')
    if any(s.count(a)!=1 for a in (R,B,*SAFE)):
        raise ValueError('unproved SDIB source envelope')
    for n in ('eh_dib_right','eh_dib_bottom','eh_dib_row'):
        if helpers.count(n+' proc near')!=1 or helpers.count(n+' endp')!=1:
            raise ValueError('missing fixed clip routine')
    s=s.replace(R,'    call eh_dib_right\nsd_clip_right:\n')
    s=s.replace(B,'    call eh_dib_bottom\nsd_clip_bottom:\n')
    s=s.replace(W,G+W)
    s=s.replace(SAFE[-1],'sd_multiply_pitch endp\n\n'+helpers+'\n\nsEnd Code\nend\n')
    if any(s.count(a)!=1 for a in SAFE[:-1]) or s.count(G+W)!=2:
        raise ValueError('altered palette path or missing guard')
    return s.replace('\n','\r\n').encode('latin1')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('source',type=Path)
    p.add_argument('fixed_ts',type=Path)
    p.add_argument('output',type=Path)
    a=p.parse_args()
    h=Path(__file__).with_name('EHDCLIP.INC').read_text('ascii')
    data=fixed(a.source.read_bytes(),a.fixed_ts.read_bytes(),h)
    with a.output.open('xb') as f:
        f.write(data)
