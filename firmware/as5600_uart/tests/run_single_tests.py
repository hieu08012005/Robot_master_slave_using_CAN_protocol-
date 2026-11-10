"""Build the single-encoder C diagnostic module and test independent read faults."""
from pathlib import Path
import shutil
import subprocess

root = Path(__file__).resolve().parents[1]
gcc = shutil.which("gcc")
if not gcc:
    raise SystemExit("Can GCC trong PATH de chay host tests.")
out = root / ".build" / "host"
out.mkdir(parents=True, exist_ok=True)
source = root / "AS5600_Single_Test"
exe = out / "test_single_encoder.exe"
subprocess.run([
    gcc, "-std=c11", "-Wall", "-Wextra", "-Werror", "-pedantic", "-O2",
    "-I", str(source), str(root / "tests" / "test_single_encoder.c"),
    str(source / "as5600_diag.c"), "-o", str(exe),
], check=True)
subprocess.run([str(exe)], check=True)
