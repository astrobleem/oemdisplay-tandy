#!/usr/bin/env python3
"""Compile and run the machine-name test on this computer."""
from pathlib import Path
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as t:
    exe = str(Path(t)/'test')
    subprocess.run(['cc', '-Wall', '-Wextra', '-Wno-write-strings', '-x', 'c', str(HERE/'TEST.C'), '-o', exe], check=True)
    sys.exit(subprocess.run([exe]).returncode)
