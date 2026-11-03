"""Build/run the actual C drivers against an edge-level, six-lane I2C model."""
from pathlib import Path
import shutil
import subprocess

root = Path(__file__).resolve().parents[1]
gcc = shutil.which("gcc")
if not gcc:
    raise SystemExit("Can GCC trong PATH de chay host tests.")
out = root / ".build" / "host"
out.mkdir(parents=True, exist_ok=True)
exe = out / "test_firmware.exe"
source = root / "AS5600_UART"
subprocess.run([
    gcc, "-std=c11", "-Wall", "-Wextra", "-Werror", "-pedantic", "-O2",
    "-I", str(source), str(root / "tests" / "test_firmware.c"),
    str(source / "soft_i2c_parallel.c"), str(source / "as5600.c"),
    str(source / "uart_report.c"), "-o", str(exe),
], check=True)
subprocess.run([str(exe)], check=True)
