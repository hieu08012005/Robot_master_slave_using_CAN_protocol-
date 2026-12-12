from pathlib import Path
import shutil
import subprocess
root=Path(__file__).resolve().parents[1]
master=root/'master_esp32'
legacy_master=root/'legacy'/'code_master_101'
slave=root/'slave_uno'
for name in ('protocol.h','protocol.c','can_io.h'):
    assert (master/name).read_bytes()==(slave/name).read_bytes(), name
assert (legacy_master/'startup_gate.h').read_bytes()==(root/'diagnostics'/'Master_CAN_Angle_Test'/'startup_gate.h').read_bytes()
build=root/'.build'/'can_tests'
build.mkdir(parents=True,exist_ok=True)
exe=build/'can_tests.exe'
gcc=shutil.which('gcc')
assert gcc, 'GCC required'
subprocess.run([gcc,'-std=c11','-Wall','-Wextra','-Werror','-pedantic','-I',str(slave),'-I',str(master),'-I',str(legacy_master),
    str(Path(__file__).with_name('test_can.c')),str(slave/'protocol.c'),str(slave/'slave_state.c'),str(master/'master_control.c'),'-lm','-o',str(exe)],check=True)
subprocess.run([str(exe)],check=True)
for scale in ('0.75', '1.0', '1.5', '3.0'):
    curve_exe=build/('scurve_'+scale+'.exe')
    subprocess.run([gcc,'-std=c11','-Wall','-Wextra','-Werror','-pedantic',
        '-DSPEED_SCALE='+scale+'f','-I',str(slave),
        str(Path(__file__).with_name('test_scurve.c')),str(slave/'protocol.c'),
        str(slave/'slave_state.c'),'-lm','-o',str(curve_exe)],check=True)
    subprocess.run([str(curve_exe)],check=True)
slave_objects=[]
for name in ('protocol.c','slave_state.c'):
    obj=build/('slave_sketch_'+name+'.o')
    subprocess.run([gcc,'-std=c11','-Wall','-Wextra','-Werror','-I',str(slave),
        '-c',str(slave/name),'-o',str(obj)],check=True)
    slave_objects.append(str(obj))
sketch_exe=build/'slave_sketch.exe'
subprocess.run([shutil.which('g++'),'-std=c++17','-Wall','-Wextra','-Werror',
    '-I',str(Path(__file__).with_name('slave_mock')),'-I',str(slave),
    str(Path(__file__).with_name('test_slave_sketch.cpp')),*slave_objects,
    '-o',str(sketch_exe)],check=True)
subprocess.run([str(sketch_exe)],check=True)
gateway=root/'gateway_nano'
for name in ('protocol.h','protocol.c','can_io.h'):
    assert (gateway/name).read_bytes()==(slave/name).read_bytes(),name
gateway_objects=list(slave_objects)
for name in ('test_master.c','pc_protocol.c'):
    obj=build/('gateway_'+name+'.o')
    subprocess.run([gcc,'-std=c11','-Wall','-Wextra','-Werror','-I',str(gateway),
        '-c',str(gateway/name),'-o',str(obj)],check=True)
    gateway_objects.append(str(obj))
gateway_exe=build/'gateway_sketch.exe'
subprocess.run([shutil.which('g++'),'-std=c++17','-Wall','-Wextra','-Werror',
    '-I',str(Path(__file__).with_name('slave_mock')),'-I',str(slave),
    str(Path(__file__).with_name('test_gateway.cpp')),*gateway_objects,'-o',str(gateway_exe)],check=True)
subprocess.run([str(gateway_exe)],check=True)
bus_exe=build/'bus_tests.exe'
subprocess.run([gcc,'-std=c11','-Wall','-Wextra','-Werror','-pedantic','-I',str(master),
    str(Path(__file__).with_name('test_bus7.c')),str(master/'soft_i2c_parallel.c'),str(master/'as5600.c'),'-o',str(bus_exe)],check=True)
subprocess.run([str(bus_exe)],check=True)
