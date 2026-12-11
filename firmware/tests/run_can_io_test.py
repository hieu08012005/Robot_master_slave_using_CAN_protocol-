"""Regression against real, installed autowp-mcp2515 1.3.1 source."""
import argparse
from pathlib import Path
import shutil
import subprocess

parser = argparse.ArgumentParser()
parser.add_argument('--library', required=True, type=Path,
                    help='Directory containing mcp2515.cpp and mcp2515.h (autowp 1.3.1)')
args = parser.parse_args()
tests = Path(__file__).resolve().parent
root = tests.parent
master = root / 'legacy' / 'code_master_101'
assert (master / 'can_io.h').read_bytes() == (root / 'slave_uno/can_io.h').read_bytes()
compiler = shutil.which('g++')
assert compiler, 'g++ required'
build = root / '.build/can_tests'
build.mkdir(parents=True, exist_ok=True)
exe = build / 'can_io_tests.exe'
subprocess.run([compiler, '-std=c++11', '-Wall', '-Wextra', '-Werror', '-pedantic',
                '-I', str(tests / 'spi_mock'), '-I', str(master), '-I', str(args.library),
                str(tests / 'test_can_io.cpp'), str(args.library / 'mcp2515.cpp'),
                str(master / 'protocol.c'),
                '-o', str(exe)], check=True)
subprocess.run([str(exe)], check=True)
