"""Exercise the same in-memory identity rules as the kernel build."""
from pathlib import Path
import subprocess
import tempfile

with tempfile.TemporaryDirectory() as scratch:
    binary = Path(scratch) / 'identity'
    subprocess.run(['xcrun', 'clang++', '-std=c++17', '-O2', '-Wall', '-Wextra',
                    '-Werror', '-Isrc', 'tests/test_identity085.cpp', '-o', binary], check=True)
    subprocess.run([binary], check=True)
