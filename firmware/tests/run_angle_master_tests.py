from pathlib import Path
import shutil
import subprocess

root = Path(__file__).resolve().parents[1]
master = root / 'diagnostics' / 'Master_CAN_Angle_Test'
slave = root / 'slave_uno'
# The standalone diagnostic uses a small fixed profile and retains its own limits.
for name in ('protocol.h', 'can_io.h'):
    assert (master / name).read_bytes() == (slave / name).read_bytes(), name
build = root / '.build' / 'can_tests'
build.mkdir(parents=True, exist_ok=True)
gcc = shutil.which('gcc')
assert gcc, 'GCC required'
exe = build / 'angle_master_tests.exe'
subprocess.run([gcc, '-std=c11', '-Wall', '-Wextra', '-Werror', '-pedantic',
                '-I', str(master), '-I', str(slave),
                str(Path(__file__).with_name('test_angle_master.c')),
                str(master / 'test_master.c'), str(slave / 'protocol.c'),
                str(slave / 'slave_state.c'), '-o', str(exe)], check=True)
subprocess.run([str(exe)], check=True)
