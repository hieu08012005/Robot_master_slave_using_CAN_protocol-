from pathlib import Path
import subprocess
import shutil
root = Path(__file__).resolve().parents[1]
src = root / "RobotMaster7"
out = root / ".build"
out.mkdir(exist_ok=True)
gcc = shutil.which("gcc")
if not gcc:
    raise SystemExit("GCC required in PATH")
for name, sources in [
    ("master", ["master_control.c"]),
    ("bus7", ["soft_i2c_parallel.c", "as5600.c"]),
]:
    exe = out / (name + ".exe")
    subprocess.run([gcc, "-std=c11", "-Wall", "-Wextra", "-Werror", "-pedantic",
                    "-I", str(src), str(root / "tests" / ("test_" + name + ".c")),
                    *[str(src / s) for s in sources], "-lm", "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
