"""Experimental HPXY fixed inquiry gate, intentionally not a bootable driver.

Apply to a disposable EGA/TSOFT.ASM after the canonical XR bounded overlay.
Default mode is an exact copied full source; --fixed-inquiry is a distinct
preselected build, not an INI setting or an in-session selector.
"""
from pathlib import Path
import argparse

GEOMETRY = '    dw 0300h,DT_RASDISPLAY,480,230,640,256,1,4\n'
INQUIRY = '    dw 0300h,DT_RASDISPLAY,240,180,320,200,1,4\n'
OLD_ENABLE = '''cBegin
    mov word ptr diag_markers,1111h
    cld
    les di,device
    test style,1
    jz enable_device
    push ds
'''
# Gate before diagnostic writes, before the caller output pointer is loaded,
# and before scratch selector allocation, BIOS mode change or band writes.
ENABLE_GUARD = '''cBegin
    test style,1
    jnz eh_fixed_inquiry
    xor ax,ax
    jmp enable_done
eh_fixed_inquiry:
    cld
    les di,device
    push ds
'''
STABLE = (
    'SCREEN_WIDTH equ 640\nSCREEN_HEIGHT equ 256\nSCREEN_W_BYTES equ 80\n',
    'shadow_bits db 64000 dup (0)',
    'shadow_tail db 17920 dup (0)',
    'shadow_device BITMAP <0,640,256,80,4,1,0,20480,0,0,0,0,0,0>',
    'physical_device BITMAP <1,640,256,80,4,1,0,20480,0,0,0,0,0,0>',
    '    mov shadow_device.bmScanSegment,200\n    mov shadow_device.bmFillBytes,1536\n',
    '    call hp_set\n',
    '    int 10h\n    call hp_reset\n',
)

def one(s, old, new):
    if s.count(old) != 1:
        raise ValueError('unexpected HPXY anchor: ' + old.splitlines()[0])
    return s.replace(old, new)

def variant(raw, fixed):
    if b'\n' in raw.replace(b'\r\n', b''):
        raise ValueError('HPXY stage must have canonical CRLF')
    s=raw.decode('latin1').replace('\r\n','\n')
    for line in STABLE:
        if s.count(line) != 1:
            raise ValueError('unexpected HPXY structure: ' + line.splitlines()[0])
    changed=one(s,GEOMETRY,INQUIRY)
    a=changed.index('cProc TEnable,')
    b=changed.index('cEnd',a)
    e=one(changed[a:b],OLD_ENABLE,ENABLE_GUARD)
    if e.count('    jmp enable_done\n')!=2 or e.count('    rep movsb\n')!=2:
        raise ValueError('unexpected Enable device/inquiry flow')
    changed=changed[:a]+e+changed[b:]
    a=changed.index('cProc TControl,')
    b=changed.index('cEnd',a)
    c=one(changed[a:b], 'cBegin\n    xor ax,ax\n    les di,input\n',
          'cBegin\n    xor ax,ax\n    jmp control_done\n    les di,input\n')
    changed=changed[:a]+c+changed[b:]
    for line in STABLE:
        if changed.count(line) != 1:
            raise ValueError('unchanged renderer binding lost')
    if not fixed:
        return raw
    return changed.replace('\n','\r\n').encode('latin1')

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('source',type=Path)
    p.add_argument('output',type=Path)
    p.add_argument('--fixed-inquiry',action='store_true')
    a=p.parse_args()
    data=variant(a.source.read_bytes(),a.fixed_inquiry)
    with a.output.open('xb') as f:
        f.write(data)

if __name__=='__main__':
    main()
