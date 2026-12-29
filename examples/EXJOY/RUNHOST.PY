#!/usr/bin/env python3
"""Compile HOSTTEST.C with JOYCORE.C using cc (C89, warnings as errors, ASan and UBSan),
run it in a scratch directory, and print PASS only when the test program exits cleanly."""
import os
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent


def main():
    with tempfile.TemporaryDirectory() as scratch:
        exe = os.path.join(scratch, 'hosttest')
        cmd = ['cc', '-std=c89', '-pedantic', '-Wall', '-Wextra', '-Werror',
               '-fsanitize=address,undefined', '-g',
               '-x', 'c', str(HERE / 'HOSTTEST.C'), '-x', 'c', str(HERE / 'JOYCORE.C'),
               '-o', exe]
        if subprocess.call(cmd) != 0:
            print('FAIL: compile')
            return 1
        env = dict(os.environ, ASAN_OPTIONS='detect_leaks=0')
        run = subprocess.run([exe], env=env, cwd=scratch, universal_newlines=True,
                             stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        sys.stdout.write(run.stdout)
        sys.stderr.write(run.stderr)
        if run.returncode != 0 or not run.stdout.startswith('PASS'):
            print('FAIL: test program')
            return 1
        print('PASS: host tests')
        return 0


if __name__ == '__main__':
    sys.exit(main())
