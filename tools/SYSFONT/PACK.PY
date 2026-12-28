"""Build the eight graphics System-font OEM archives; publish qualified ones.

No native installer, checksums or inventory files are generated. Historical
full-install packets and all other release assets remain unchanged.
"""
from pathlib import Path
import argparse,http.client,importlib.machinery as M,io,json,os,subprocess,tempfile,time,urllib.request,zipfile
ROOT=Path(__file__).resolve().parents[2]
PREP=M.SourceFileLoader('system_oem',str(ROOT/'tools/FONTPACK/PREPARE.PY')).load_module()
PACKETS=(
 ('SFTANDY.ZIP','WINXT','tools/FONTPACK/BIN/WINXT.ZIP'),
 ('SFCGA.ZIP','CGA','downloads/FRESH/CGA.ZIP'),
 ('SFPCJR.ZIP','JRPAN','downloads/PAN/JRPAN.ZIP'),
 ('SFPCP.ZIP','CPPAN','downloads/PAN/CPPAN.ZIP'),
 ('SF1512.ZIP','PC1512','downloads/experimental/PC1512/PC1512.ZIP'),
 ('SFTGA2.ZIP','T2EXP','downloads/experimental/TGA2/TNDYV2.ZIP'),
 ('SFPC1.ZIP','PC1','downloads/experimental/yamaha/PC1.ZIP'),
 ('SFYAMA.ZIP','YAMAHA','downloads/experimental/yamaha/YAMAHA.ZIP'))
REPO='astrobleem/oemdisplay-tandy'
TAG='windows-xt'
# These two exact rebuilds passed real-mode Setup and first Windows startup.
# The panning archives' native guard pins match their shipped drivers, but the
# exact published ZIPs have no recorded end-to-end installation run. The other
# candidates have not independently passed installation and are not release replacements.
QUALIFIED=('SFTANDY.ZIP','SFCGA.ZIP')

def build(out):
 out.mkdir(parents=True,exist_ok=False)
 with tempfile.TemporaryDirectory() as tmp:
  for name,folder,source in PACKETS:
   tree=Path(tmp)/folder;PREP.drivers(tree,ROOT/source)
   with zipfile.ZipFile(out/name,'w',compression=zipfile.ZIP_STORED) as z:
    for p in sorted(tree.rglob('*')):
     if p.is_file():
      item=zipfile.ZipInfo(folder+'/'+p.relative_to(tree).as_posix(),(1980,1,1,0,0,0))
      item.create_system=0;item.external_attr=32;z.writestr(item,p.read_bytes())
   print('Built',name)

def verify(folder):
 with tempfile.TemporaryDirectory() as tmp:
  expected=Path(tmp)/'expected';build(expected)
  for name,root,source in PACKETS:
   data=(folder/name).read_bytes()
   if data!=(expected/name).read_bytes():raise ValueError('Archive differs: '+name)
   with zipfile.ZipFile(io.BytesIO(data)) as z:
    for member in z.namelist():
     if member.upper().endswith(('.JSN','.JSON','.SHA','.SUM')):raise ValueError('Unexpected record: '+member)
    for font in ('CG1SYS.FON','CG2SYS.FON','XTCSYS.FON','XTESYS.FON'):
     if root+'/'+font in z.namelist():
      if z.read(root+'/'+font)!=(ROOT/'tools/SYSFONT/BIN'/font).read_bytes():raise ValueError('System resource differs')
   print('PASS exact consumer archive',name)

def gh(*args):return subprocess.check_output(['gh',*args],text=True)
def download(url):
 req=urllib.request.Request(url,headers={'User-Agent':'Windows-XT-System-fonts','Cache-Control':'no-cache'})
 with urllib.request.urlopen(req,timeout=15) as response:return response.read()
def readback(url,expected=None,length=None):
 for attempt in range(4):
  try:
   data=download(url)
   if length is not None and len(data)!=length:raise ValueError('Listed download size differs: '+url)
   if expected is not None and data!=expected:raise ValueError('Anonymous content differs: '+url)
   return data
  except (OSError,ValueError,http.client.HTTPException):
   if attempt==3:raise
   time.sleep(5)
def main_head():return json.loads(gh('api','repos/'+REPO+'/git/ref/heads/main'))['object']['sha']
def publish(folder,commit):
 head=subprocess.check_output(['git','rev-parse','HEAD'],cwd=ROOT,text=True).strip()
 if not (commit==head==os.environ.get('GITHUB_SHA') and os.environ.get('GITHUB_REPOSITORY')==REPO and os.environ.get('GITHUB_EVENT_NAME')=='push' and os.environ.get('GITHUB_REF')=='refs/heads/main'):
  raise ValueError('Publication requires exact authorized main-push workflow')
 verify(folder)
 before=json.loads(gh('api','repos/'+REPO+'/releases/tags/'+TAG))
 original={x['name']:(x['id'],x['size'],x['updated_at']) for x in before['assets']}
 uploaded=set()
 # Read every existing eligible asset before any mutation. An unavailable
 # listed download must not be treated as missing or safe to overwrite.
 ready=[]
 for name in QUALIFIED:
  if main_head()!=commit:raise ValueError('Main advanced; publication stopped')
  url='https://github.com/'+REPO+'/releases/download/'+TAG+'/'+name
  data=(folder/name).read_bytes()
  if name in original and readback(url,length=original[name][1])==data:
   print('PASS anonymous public download unchanged, no upload',name)
  else:ready.append((name,url,data))
 for name,url,data in ready:
  if main_head()!=commit:raise ValueError('Main advanced; publication stopped')
  gh('release','upload',TAG,str(folder/name),'--clobber','--repo',REPO)
  uploaded.add(name)
  readback(url,data)
  print('PASS anonymous public download',name)
 after=json.loads(gh('api','repos/'+REPO+'/releases/tags/'+TAG))
 preserved={name:row for name,row in original.items() if name not in uploaded}
 actual={x['name']:(x['id'],x['size'],x['updated_at']) for x in after['assets'] if x['name'] not in uploaded}
 if actual!=preserved:raise ValueError('Unchanged release assets did not stay identical')
 print('PASS preserved all unchanged release assets; exact publication commit',commit)
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--out',type=Path);p.add_argument('--verify',type=Path);p.add_argument('--publish',type=Path);p.add_argument('--commit');a=p.parse_args()
 if sum(x is not None for x in (a.out,a.verify,a.publish))!=1:p.error('Choose one operation')
 if a.out:build(a.out)
 elif a.verify:verify(a.verify)
 else:publish(a.publish,a.commit)
