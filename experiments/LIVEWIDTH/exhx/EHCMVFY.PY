"""Verify the detached Win3 data-only classifier and original stock receipt."""
from importlib.machinery import SourceFileLoader
from pathlib import Path
import sys

work=Path(sys.argv[1])
source=Path(__file__).resolve().parent
ne=SourceFileLoader('ehne',str(source/'EHNE.PY')).load_module()
exe=work/'build'/'EHROLE.EXE'
image=ne.NE(exe)
assert image.field(0x3e)<=0x300 and not image.exports()
expected={
    'KERNEL':{1,3,5,6,7,15,16,17,23,24,30,81,83,86,91,102,115,132,137,178},
    'USER':{5,7,420}}
assert image.imports()=={(name,i) for name,isos in expected.items() for i in isos}
c=work/'C'
assert exe.read_bytes()==(c/'EHROLE.EXE').read_bytes()
assert not (c/'DENY.OK').exists()
assert (c/'RETURN.OK').read_text().strip()=='DOS_RETURN'
assert (c/'EHROLE.LOG').read_text().splitlines()==[
    'REAL_WIN3=1','EHCMD_WORDS=524288','EHCMD_INKS=256','EHCMD_NULLS=2','PASS=1']
for name,ordinals in expected.items():
    lib=ne.NE(c/'WINDOWS'/'SYSTEM'/(name+'.EXE'))
    assert ordinals<=lib.exports()
assert 'EHROLE LINK PASS' in (work/'build'/'BUILD.LOG').read_text()
print('PASS: detached exhaustive classifier; 23 exact stock imports; no new dispatcher/export; DOS_RETURN.')
