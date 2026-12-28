#!/usr/bin/env python3
"""Compile the Fly Swat rules test (TESTHOST.C with GAME.H) as C89 and run it.

Needs a host C compiler and sanitizers. No Windows files are used.
"""
from pathlib import Path
import os
import subprocess
import tempfile

src = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory(prefix='swat-host-') as td:
    exe = Path(td) / 'swattest'
    subprocess.run(['cc', '-x', 'c', '-std=c89', '-Wall', '-Wextra', '-Werror',
                    '-fsanitize=address,undefined', '-g', '-I', str(src),
                    str(src / 'TESTHOST.C'), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], env={**os.environ, 'ASAN_OPTIONS': 'detect_leaks=0'}, check=True)
