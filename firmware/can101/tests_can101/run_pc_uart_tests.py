from pathlib import Path
import shutil
import subprocess
r=Path(__file__).resolve().parents[1]
m=r/'code_master_uart_101'
s=r/'code_slave_101'
out=r/'.build'/'pc_uart_tests.exe'
out.parent.mkdir(exist_ok=True)
for name in ('protocol.c','protocol.h','can_io.h'):
    assert (m/name).read_bytes()==(s/name).read_bytes(),name
subprocess.run([shutil.which('gcc'),'-std=c11','-Wall','-Wextra','-Werror','-pedantic',
    '-I',str(m),'-I',str(s),str(Path(__file__).with_name('test_pc_uart.c')),
    str(m/'pc_protocol.c'),str(m/'protocol.c'),str(m/'test_master.c'),str(s/'slave_state.c'),str(m/'master_control.c'),
    '-lm','-o',str(out)],check=True)
subprocess.run([str(out)],check=True)
objects=[]
for folder,name in [(m,'protocol.c'),(m,'pc_protocol.c'),(m,'test_master.c'),(m,'master_control.c'),(s,'slave_state.c')]:
    obj=out.parent/('pc_'+name+'.o');objects.append(str(obj))
    subprocess.run([shutil.which('gcc'),'-std=c11','-Wall','-Wextra','-Werror','-I',str(m),'-I',str(s),
                    '-c',str(folder/name),'-o',str(obj)],check=True)
sketch=out.parent/'pc_uart_sketch.exe'
subprocess.run([shutil.which('g++'),'-std=c++17','-Wall','-Wextra','-Werror',
    '-I',str(Path(__file__).with_name('uart_mock')),'-I',str(s),'-I',str(m),
    str(Path(__file__).with_name('test_uart_sketch.cpp')),*objects,'-o',str(sketch)],check=True)
subprocess.run([str(sketch)],check=True)
