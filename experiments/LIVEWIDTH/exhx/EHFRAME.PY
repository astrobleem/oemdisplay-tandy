"""Summarize an already observed TOutput entry frame. Does not capture memory."""
import argparse
import json
from pathlib import Path
import re
import struct

ENTRY = re.compile(r'[0-9a-fA-F]{4}:[0-9a-fA-F]{4}\Z')

def decode(frame, actual_csip, expected_csip):
    if (not ENTRY.fullmatch(actual_csip) or not ENTRY.fullmatch(expected_csip) or
        actual_csip.lower()!=expected_csip.lower() or len(frame)!=32):
        raise ValueError('wrong or incomplete pre-prologue observation')
    # Stock FAR PASCAL frame at entry; there are no dereferences of these
    # far values. Return CS:IP and raw argument addresses are discarded.
    rip,rcs,clip,mode,brush,pen,points,count,style,dst=struct.unpack('<HH5IHHI',frame)
    return dict(style=style,count=count, dst_null=(dst==0),
                points_null=(points==0),pen_null=(pen==0),brush_null=(brush==0),
                mode_null=(mode==0),clip_null=(clip==0))

def selftest():
    frame=struct.pack('<HH5IHHI',0x1133,0x7722,0,0x11112222,0,0x0001,0xffff1111,2,18,0x10000000)
    assert decode(frame,'175D:09D1','175d:09d1')==dict(style=18,count=2,
        dst_null=False,points_null=False,pen_null=False,brush_null=True,
        mode_null=False,clip_null=True)
    for data,hit in ((frame[:-1],'175D:09D1'),(frame+b'X','175D:09D1'),
                     (frame,'175D:09D2'),(frame,'175D:9D1')):
        try:
            decode(data,hit,'175D:09D1')
        except ValueError:
            continue
        raise AssertionError('unverified frame accepted')
    print('EHFRAME synthetic controls PASS; no active frame was captured.')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--self-test',action='store_true')
    p.add_argument('--frame',type=Path)
    p.add_argument('--actual-csip')
    p.add_argument('--expected-csip')
    a=p.parse_args()
    if a.self_test:
        selftest()
    else:
        if not (a.frame and a.actual_csip and a.expected_csip):
            p.error('an exact externally captured frame and both CS:IP values are required')
        print(json.dumps(decode(a.frame.read_bytes(),a.actual_csip,a.expected_csip),sort_keys=True))
