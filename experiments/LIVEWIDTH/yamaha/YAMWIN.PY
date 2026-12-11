"""Build private Yamaha B800 Windows viewport; no physical test or user UI."""
import argparse, fcntl, importlib.machinery, pathlib, shutil, sys, tempfile
HERE=pathlib.Path(__file__).resolve().parent
ROOT=HERE.parents[2]
def load(name,p): return importlib.machinery.SourceFileLoader(name,str(p)).load_module()
def main():
 p=argparse.ArgumentParser(description=__doc__)
 for n in ("tools","dosbox","lease","out"): p.add_argument("--"+n,type=lambda x:pathlib.Path(x).resolve(),required=True)
 a=p.parse_args()
 lib=ROOT/"src/tandysw"
 sys.path.insert(0,str(lib))
 build=load("yamaha_build88",lib/"BUILD88.PY")
 initial=build.bounded_run
 staged=False
 def assemble(cmd,env,log,timeout=120):
    nonlocal staged
    if not staged:
      load("yb_port",HERE/"YAMPORT.PY").stage(a.out/"renderer",a.out/"resources")
      staged=True
    return initial(cmd+["-c","exit"],dict(env,HOME=str(a.out)),log,timeout)
 build.bounded_run=assemble
 a.out.parent.mkdir(parents=True,exist_ok=True)
 with tempfile.TemporaryDirectory(prefix="yampan-view-",dir=a.out.parent) as tmp:
    view=pathlib.Path(tmp)
    for n in ("BIN","DDK","LIB","INCLUDE"):(view/n).symlink_to(a.tools/n,target_is_directory=True)
    (view/"src").symlink_to(ROOT/"src",target_is_directory=True)
    sys.argv=["BUILD88.PY","--repo",str(view),"--dosbox",str(a.dosbox),"--out",str(a.out),"--mode","160x200x16"]
    with a.lease.open("rb") as lock:
       fcntl.flock(lock,fcntl.LOCK_EX)
       build.main()
 shutil.copyfile(a.out/"TNDY160.DRV",a.out/"YAMWIN.DRV")
 print("YAMWIN.DRV: private same-backing cold 160x200 / 320x400, native 160x200 B800 viewport")
if __name__=="__main__": main()
