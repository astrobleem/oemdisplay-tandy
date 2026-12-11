"""Private build of guarded PCjr 640x400 raster; no images are opened."""
import argparse, fcntl, importlib.machinery, pathlib, shutil, sys, tempfile
HERE=pathlib.Path(__file__).resolve().parent
ROOT=HERE.parents[2]
def load(name,p): return importlib.machinery.SourceFileLoader(name,str(p)).load_module()
def main():
 p=argparse.ArgumentParser(description=__doc__)
 for n in ("tools","dosbox","lease","out"): p.add_argument("--"+n,type=pathlib.Path,required=True)
 fixtures=p.add_mutually_exclusive_group()
 fixtures.add_argument("--boot-profiles",action="store_true",help="Private same-binary fixed/full cold profiles")
 fixtures.add_argument("--coherent-fixture",action="store_true",help="Owned Win3 private transaction, not user control")
 a=p.parse_args()
 tools,exe,out=a.tools.resolve(),a.dosbox.resolve(),a.out.resolve()
 if out.exists(): raise ValueError("Require fresh output")
 lane=load("pcjr_pan_stage",HERE/"PANPORT.PY")
 xy=load("pcjr_panxy",ROOT/"src/panxy/PATCH.PY")
 lib=ROOT/"src/tandysw"
 sys.path.insert(0,str(lib))
 build=load("pcjr_build88",lib/"BUILD88.PY")
 initial=build.bounded_run
 staged=False
 def assemble(cmd,env,log,timeout=120):
    nonlocal staged
    if not staged:
      ega=out/"renderer/EGA"
      xy.patch_staged(ega,"pcjr")
      lane.stage(ega)
      if a.boot_profiles or a.coherent_fixture:
         load("pcjr_pan_boot",HERE/"PANBOOT.PY").stage(ega)
      if a.coherent_fixture:
         load("pcjr_pan_txn",HERE/"PANTXN.PY").stage(ega)
      staged=True
    return initial(cmd+["-c","exit"],dict(env,HOME=str(out)),log,timeout)
 build.bounded_run=assemble
 out.parent.mkdir(parents=True,exist_ok=True)
 with tempfile.TemporaryDirectory(prefix="jrpan-view-",dir=out.parent) as tmp:
    view=pathlib.Path(tmp)
    for name in ("BIN","DDK","LIB","INCLUDE"):
       (view/name).symlink_to(tools/name,target_is_directory=True)
    (view/"src").symlink_to(ROOT/"src",target_is_directory=True)
    sys.argv=["BUILD88.PY","--repo",str(view),"--dosbox",str(exe),"--out",str(out)]
    with a.lease.resolve().open("rb") as l:
       fcntl.flock(l,fcntl.LOCK_EX)
       build.main()
    name=("JRBOOT.DRV" if a.boot_profiles else "JRTXN.DRV" if a.coherent_fixture else "JRPANG.DRV")
    shutil.copyfile(out/"TANDY88.DRV",out/name)
    mode=("same-backing fixed/full cold profiles" if a.boot_profiles else
          "owned-shell coherent transaction fixture" if a.coherent_fixture else "privately guarded PCjr viewport prerequisite")
    print(name+": "+mode+"; no live geometry claim")
if __name__=="__main__": main()
