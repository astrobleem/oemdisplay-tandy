"""Create a private B000 aperture model from an owner's vid_cga_v6355.c.
This changes only mapping plus observational mode logging. Not an
Olivetti BIOS or PC1 machine model. Never edit a stock emulator in place.
"""
from pathlib import Path
import sys

def adapt(data):
    # The recovered model was staged on LF sources. Preserve a uniformly
    # CRLF Windows checkout byte-for-byte outside the original two edits.
    crlf=b"\r\n" in data
    if crlf:
        normalized=data.replace(b"\r\n",b"\n")
        if normalized.replace(b"\n",b"\r\n")!=data:
            raise ValueError("Mixed source line endings")
        data=normalized
    old=b'mem_mapping_add(&v6355->mapping, 0xb8000, 0x08000,'
    out=b'v6355_out(uint16_t addr, uint8_t val, void *priv)\n{'
    if data.count(old)!=1 or data.count(out)!=1 or b'v6355->vram[addr & 0x3fff]' not in data:
        raise ValueError('Expected V6355 register and mirrored 16 KiB aperture')
    data=data.replace(old,b'mem_mapping_add(&v6355->mapping, 0xb0000, 0x10000,')
    data=data.replace(out,out+b'\n    if (addr == 0x3d8 || addr == 0x3d9) fprintf(stderr, "\\nmode %04x=%02x\\n", addr, val);')
    return data.replace(b'\n',b'\r\n') if crlf else data

if __name__=='__main__':
    if len(sys.argv)!=3:raise SystemExit('MODEL.PY original-source.c new-private-copy.c')
    result=adapt(Path(sys.argv[1]).read_bytes())
    with Path(sys.argv[2]).open('xb') as f:f.write(result)
