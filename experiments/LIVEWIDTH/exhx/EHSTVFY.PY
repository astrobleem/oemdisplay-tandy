"""Verify the stock memory-DC witness, not a frame capture."""
from importlib.machinery import SourceFileLoader
from pathlib import Path
import re
import sys

work,debugprobe=map(Path,sys.argv[1:])
source=Path(__file__).resolve().parent
ne=SourceFileLoader('ehne',str(source/'EHNE.PY')).load_module()
decoder=SourceFileLoader('ehframe',str(source/'EHFRAME.PY')).load_module()
exe=work/'build'/'EHSTOCK.EXE'
image=ne.NE(exe)
assert image.field(0x3e)<=0x300 and not image.exports()
imports=image.imports()
assert {m for m,_ in imports}=={'KERNEL','USER','GDI'}
c=work/'C'
assert exe.read_bytes()==(c/'EHSTOCK.EXE').read_bytes()
assert (c/'RETURN.OK').read_text().strip()=='DOS_RETURN'
assert not (c/'DENY.OK').exists()
names='''REAL_WIN3 STOCK_OUTPUT_EXPORT_ONLY OWNED_MEMORY_TARGET MEMORY_OBJECTS_SELECTED
WHITE_SCRATCH_SEED COPY_ROP_SELECTED OBS_READY_NO_FRAME STOCK_POLYLINE
DRAWN_INSIDE_STAYS_IN_SCRATCH PEN_RESTORED BITMAP_RESTORED PEN_FREED BITMAP_FREED
DC_FREED WITNESS_PASS'''.split()
assert (c/'EHSTOCK.LOG').read_text().splitlines()==[n+'=1' for n in names]
assert re.fullmatch(r'OUTPUT=[0-9a-fA-F]{4}:09d1', (c/'HPENTRY.TXT').read_text().strip(), re.I)
assert (debugprobe/'START.TXT').read_text().strip()=='AUTOEXEC_RAN'
assert (debugprobe/'CMD.TXT').read_text().strip()=='COMMAND_RETURNED'
assert 'Bad command or filename - "DEBUGBOX"' in (debugprobe/'host.log').read_text(errors='replace')
decoder.selftest()
print('PASS: exact stock scratch polyline and export binding; debugger absent in canonical binary; NO ACTIVE FRAME.')
