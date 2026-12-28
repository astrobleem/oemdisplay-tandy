#!/usr/bin/env python3
"""Take Wonderland Royal Pinball from its own repository and pin the exact file.

  python3 -B examples/PINBALL/UPDATE.PY CLONE [--ref origin/main]   copy the game and record it in PIN.JSN
  python3 -B examples/PINBALL/UPDATE.PY --check                     compare the copy here with PIN.JSN

CLONE is a local clone of https://github.com/astrobleem/wonderland-pinball that you have
fetched yourself. This script downloads nothing.
"""
from pathlib import Path
import argparse
import hashlib
import json
import subprocess
import sys

HERE = Path(__file__).resolve().parent
SOURCE = 'https://github.com/astrobleem/wonderland-pinball'
FILES = {'PINBALL.EXE': 'windows/PINBALL.EXE', 'LICENSE.TXT': 'LICENSE'}


def git(clone, *command):
    return subprocess.run(['git', '-C', str(clone), *command], check=True, capture_output=True).stdout


def identity(data):
    return dict(bytes=len(data), sha256=hashlib.sha256(data).hexdigest())


def check():
    pin = json.loads((HERE/'PIN.JSN').read_text())
    wrong = [n for n, want in pin['files'].items() if identity((HERE/n).read_bytes()) != want]
    print('FAIL '+', '.join(wrong) if wrong else 'PASS '+pin['commit'][:12]+' '+str(pin['files']['PINBALL.EXE']['bytes'])+' bytes')
    return bool(wrong)


def update(clone, ref):
    commit = git(clone, 'rev-parse', ref+'^{commit}').decode().strip()
    files = {}
    for name, path in FILES.items():
        data = git(clone, 'show', commit+':'+path)
        if name.endswith('.TXT'):
            data = data.replace(b'\r\n', b'\n').replace(b'\n', b'\r\n')
        elif data[:2] != b'MZ':
            raise SystemExit(path+' is not a program')
        (HERE/name).write_bytes(data)
        files[name] = identity(data)
    text = json.dumps(dict(source=SOURCE, commit=commit, files=files), indent=1)+'\n'
    (HERE/'PIN.JSN').write_bytes(text.replace('\n', '\r\n').encode())
    return check()


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('clone', type=Path, nargs='?')
    p.add_argument('--ref', default='origin/main')
    p.add_argument('--check', action='store_true')
    a = p.parse_args()
    if a.check == bool(a.clone):
        p.error('give a clone, or --check')
    return check() if a.check else update(a.clone, a.ref)


if __name__ == '__main__':
    sys.exit(main())
