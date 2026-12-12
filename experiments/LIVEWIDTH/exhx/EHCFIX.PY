"""Extend the inert fixed HPXY inquiry with prepared, still inactive BITMAPs."""
from pathlib import Path
import argparse

SCREEN='SCREEN_WIDTH equ 640\nSCREEN_HEIGHT equ 256\nSCREEN_W_BYTES equ 80\n'
INQUIRY='    dw 0300h,DT_RASDISPLAY,240,180,320,200,1,4\n'
DENY='    test style,1\n    jnz eh_fixed_inquiry\n    xor ax,ax\n    jmp enable_done\n'
GRAPHICS_DENY='    xor ax,ax\n    jmp control_done\n    les di,input\n'
ROW='    mov ds,dx\n    mov dx,320\n    mul dx\n    mov si,ax\n'
PLANES='    mov ah,[si]\n    mov bl,[si+80]\n    mov bh,[si+160]\n    mov dh,[si+240]\n'
FULL_S='shadow_device BITMAP <0,640,256,80,4,1,0,20480,0,0,0,0,0,0>'
FULL_P='physical_device BITMAP <1,640,256,80,4,1,0,20480,0,0,0,0,0,0>'
FIX_S='shadow_device BITMAP <0,320,200,80,4,1,0,16000,0,0,0,0,0,0>'
FIX_P='physical_device BITMAP <1,320,200,80,4,1,0,16000,0,0,0,0,0,0>'
STABLE=(SCREEN,INQUIRY,DENY,GRAPHICS_DENY,ROW,PLANES,
        'shadow_bits db 64000 dup (0)', 'shadow_tail db 17920 dup (0)',
        '    mov shadow_device.bmScanSegment,200\n    mov shadow_device.bmFillBytes,1536\n',
        'enable_done:\ncEnd\n')


def one(s,old,new):
    if s.count(old)!=1:
        raise ValueError('unexpected HPXY binding: '+old.splitlines()[0])
    return s.replace(old,new)


def fix(raw,span):
    if b'\n' in raw.replace(b'\r\n',b''):
        raise ValueError('input is not canonical DOS text')
    s=raw.decode('latin1').replace('\r\n','\n')
    for anchor in STABLE:
        if s.count(anchor)!=1:
            raise ValueError('unexpected HPXY binding: '+anchor.splitlines()[0])
    if 'eh_fixed_span proc near\n' not in span or 'eh_fixed_span endp\n' not in span:
        raise ValueError('missing self-contained span routine')
    s=one(s,FULL_S,FIX_S)
    s=one(s,FULL_P,FIX_P)
    s=one(s,STABLE[-1],STABLE[-1]+'\n'+span+'\n')
    return s.replace('\n','\r\n').encode('latin1')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('source',type=Path)
    p.add_argument('output',type=Path)
    a=p.parse_args()
    span=Path(__file__).with_name('EHXSPAN.INC').read_text('ascii')
    with a.output.open('xb') as f:
        f.write(fix(a.source.read_bytes(),span))
