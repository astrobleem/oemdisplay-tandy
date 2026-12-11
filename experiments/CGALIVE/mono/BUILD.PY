"""Build the guarded IBM CGA width prototype without touching a released driver."""
from pathlib import Path
import argparse

here = Path(__file__).resolve().parent

def build(repo, tools, dosbox, lease, out):
    upstream = here.parent / 'rgbi' / 'BUILD.PY'
    source = upstream.read_text()
    replacements = (
        ("    write(w/'CGLOCK.H',read(HERE/'CGLOCK.H'))",
         "    write(w/'CGLOCK.H',read(HERE/'CGLOCK.H'))\n    write(w/'CLAMP.H',read(HERE/'CLAMP.H'))"),
        ("mode='160x100x16pan'", "mode='640x200x2'"),
        ("module(HERE/'PORT.PY').adapt(stage,r,owned)",
         "module(HERE/'MONOPORT.PY').port(r)"),
        ("elif owned:make_witness(out/'witness',tools,res,dosbox,HERE/'CGTXN.C',('TestWnd @1',))",
         "elif owned:make_witness(out/'witness',tools,res,dosbox,HERE/'MONOWIN.C',('TestWnd @1',))"),
    )
    for old, new in replacements:
        if source.count(old) != 1:
            raise ValueError("Unexpected RGBI build input: " + old)
        source = source.replace(old, new)
    ctx = {'__file__': str(here / 'BUILD.PY'), '__name__': 'cga_mono_build'}
    exec(compile(source, str(upstream), 'exec'), ctx)
    ctx['build'](repo, tools, dosbox, lease, out, owned=True)

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('repo', 'tools', 'dosbox', 'lease', 'out'):
        parser.add_argument('--' + name, type=lambda arg: Path(arg).resolve(), required=True)
    build(**vars(parser.parse_args()))
