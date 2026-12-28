#!/usr/bin/env python3
"""Compile and run the star math test on this computer."""
from pathlib import Path
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as t:
    exe = str(Path(t)/'test')
    subprocess.run(['cc', '-std=c89', '-Wall', '-Wno-unused', '-I', str(HERE), '-x', 'c', str(HERE/'TESTMATH.C'), '-o', exe], check=True)
    sys.exit(subprocess.run([exe]).returncode)
