"""Check the public CGA.ZIP against this source before it can be published.

Stages the payload again, compares every CGA member, and requires the bundled
SETUP.EXE to carry exactly this inventory's sizes and CRCs. No compiler, emulator
or network is used, and it says nothing about Windows or hardware.
"""
from pathlib import Path
import importlib.machinery as M,re,struct,sys,tempfile,zipfile
ROOT=Path(__file__).resolve().parents[2]

def check(path):
 with zipfile.ZipFile(path) as z:body={n:z.read(n) for n in z.namelist()}
 with tempfile.TemporaryDirectory() as tmp:
  out=Path(tmp)/'native'
  M.SourceFileLoader('stage_cga',str(ROOT/'tools/RESUI/BUILD320.PY')).load_module().stage(out)
  staged={'CGA/'+p.name:p.read_bytes() for p in (out/'packet/CGA').iterdir()}
  header=(out/'native-src/CGAPINS.H').read_text()
  guide=(out/'packet/README.TXT').read_bytes()
 if {n:b for n,b in body.items() if n.startswith('CGA/')}!=staged:raise ValueError('CGA payload differs from this source')
 if body['CGAOLD.TXT']!=guide or body['README.TXT']!=(ROOT/'src/cga/FRESH.TXT').read_bytes():raise ValueError('Packet guide differs from this source')
 exe=body['SETUP.EXE'];token=re.search(r'cga_packet_id="([0-9a-f]{64})"',header)[1].encode()
 rows=re.findall(r'\{cgan\d+,(?:cgan\d+|""),(\d+)UL,0x([0-9a-f]{8})UL\}',header)
 if token not in exe or len(rows)!=len(staged)+1:raise ValueError('SETUP.EXE was not built from this inventory')
 # The compiled table: two near pointers, size and CRC per row, in order.
 table=b''.join(rb'[\s\S]{4}'+re.escape(struct.pack('<II',int(size),int(crc,16))) for size,crc in rows)
 if len(re.findall(table,exe))!=1:raise ValueError('SETUP.EXE inventory table differs')
 print('PASS',path,len(staged),'payload files match this source and the compiled installer inventory')

if __name__=='__main__':check(Path(sys.argv[1]) if len(sys.argv)>1 else ROOT/'downloads/RESUI/CGA.ZIP')
