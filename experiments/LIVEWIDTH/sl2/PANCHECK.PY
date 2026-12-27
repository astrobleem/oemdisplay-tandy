"""Reject partial or inconsistent T2 video viewport witness output.

Pass APPCHK.LOG, DOS.OK, GUARD.TXT and FINAL.TXT extracted from the same
disposable test disk after the guest process has exited.
"""
from pathlib import Path
import re

def verify(witness,exit_marker,initial,final):
    def require(condition,message):
        if not condition:raise ValueError(message)
    require(exit_marker.strip()=='EXITED','guest did not finish in DOS')
    require(initial.strip()=='T2RESV: 48K Video II page reserved. Start Windows with WIN /R.','no verified DOS reservation')
    require(final.strip()=='T2RESV: Video II reservation already installed.','no final reservation check')
    lines=iter(witness.splitlines())
    def take():
        line=next(lines,None)
        require(line is not None,'truncated witness')
        return line
    require(take()=='SL/2 Windows horizontal panning witness','not the SL/2 guest')
    handles=None
    for n,origin in enumerate((0,0,320,320,0,640,0,640)):
        if n==3:require(take()=='NATIVE START BUTTON visible in right crop','Start lost')
        if n in (0,6):require(take()=='START PANNING opened native panel','missing Start request')
        if n in (1,3):require(take()=='START OPTIONS reopened native panel','missing settings')
        if n in (2,4):
            m=re.fullmatch(r'NATIVE BUTTON: cursor logical (\d+) -> (\d+), same visible position',take())
            require(m and int(m[2])-int(m[1])==(320 if n==2 else -320),'button did not track cursor')
        m=re.fullmatch(r'PASS stage=(\d+) origin=(\d+) phys=(\d+) note=([0-9a-fA-F]+) edit=([0-9a-fA-F]+) text=([A-Za-z]+) pointer=(\d+) -> 32',take())
        require(m and (int(m[1]),int(m[2]),int(m[3]))==(n,origin,640 if origin==640 else 320),'wrong viewport')
        pair=(int(m[4],16),int(m[5],16))
        require(all(pair) and pair[0]!=pair[1] and (handles is None or pair==handles),'Notepad changed')
        handles=pair
        require(m[6]=='PanMenus'[:n+1] and int(m[7])==(352 if origin==320 else 32),'input failed')
    require(re.fullmatch(r'PASS state=4 round=8 ticks=\d+',take()) and next(lines,None) is None,'missing clean application exit')
    return 8

if __name__=='__main__':
    import sys
    print('Verified',verify(*(Path(f).read_text('latin1') for f in sys.argv[1:])),'SL/2 guest stages and DOS exit')
