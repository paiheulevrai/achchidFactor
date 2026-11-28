"""Build true Braids reference, C89 host port and real DSP56300 port; validate both."""
from pathlib import Path
import os
import subprocess
import sys

HERE=Path(__file__).resolve().parent
ANALYSIS=HERE.parents[1]
MUTABLE=HERE.parents[2]/'chipnomad_lib/external/mutable'
TOOLS=Path(os.environ['ACHCHID_DSP_SDK'])
EMU=ANALYSIS/'dsp56300/source'
LIB=ANALYSIS/'emulator-build-win/source'
env=os.environ.copy()
env['PATH']=str(TOOLS)+';C:/msys64/mingw64/bin;'+env['PATH']
env['G563_EXEC_PREFIX']=str(TOOLS)+os.sep
optimize=sys.argv[1:]==['--optimize']
if sys.argv[1:] and not optimize:raise SystemExit('Usage: build.py [--optimize]')
def run(name,command):
    r=subprocess.run([str(x) for x in command],cwd=HERE,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=90)
    (HERE/(name+'.log')).write_bytes(r.stdout)
    print(f'{name}: exit {r.returncode}',flush=True)
    if r.returncode:
        print(r.stdout.decode(errors='replace'))
        raise SystemExit(r.returncode)
    return r.stdout

# Preserve the complete upstream license alongside the derived C89 source.
source=(MUTABLE/'braids/analog_oscillator.cc').read_text()
(HERE/'LICENSE.mutable').write_text('\n'.join(source.splitlines()[:26])+'\n')
run('reference-build',['C:/msys64/mingw64/bin/g++.exe','-std=c++17','-O2','-fwrapv','-DTEST','-I'+str(MUTABLE),
    'reference.cpp',*[MUTABLE/'braids'/x for x in ['analog_oscillator.cc','digital_oscillator.cc','macro_oscillator.cc','resources.cc']],
    MUTABLE/'stmlib/utils/random.cc','-o','reference.exe'])
print(run('reference-generate',[HERE/'reference.exe']).decode())
run('host-build',['C:/msys64/mingw64/bin/gcc.exe','-std=c89','-O2','-pedantic','-Wall','-Wextra','-Werror','-DACH_HOST','csaw.c','swarm.c','analog.c','test.c','-o','test.exe'])
print(run('host-validation',[HERE/'test.exe']).decode())
assembly=run('swarm-assemble',[TOOLS/'asm56300.exe','-B','fastmath/swarm_advance_native.cln','--','fastmath/swarm_advance.asm'])
if b'WARNING' in assembly:raise SystemExit('Native SWARM assembler warning: inspect swarm-assemble.log')
assembly=run('sine-assemble',[TOOLS/'asm56300.exe','-B','fastmath/sine_kernel_native.cln','--','fastmath/sine_kernel.asm'])
if b'WARNING' in assembly:raise SystemExit('Native SINE/TRIANGLE assembler warning: inspect sine-assemble.log')
run('dsp-build',[TOOLS/'g563c.exe','-I'+str(TOOLS/'include'),'-B'+str(TOOLS/'lib')+os.sep,
    *(['-O'] if optimize else []),'-fno-strength-reduce','csaw.c','swarm.c','analog.c','test.c',
    'fastmath/swarm_advance_native.cln','fastmath/sine_kernel_native.cln','-o','csaw.cld'])
(HERE/'csaw.lod').write_bytes(run('dsp-lod',[TOOLS/'cldlod.exe','csaw.cld']))
run('emulator-build',['C:/msys64/mingw64/bin/g++.exe','-std=c++17','-O2','-fconstexpr-loop-limit=10000000',
    '-DDSP56K_FORCE_INTERPRETER=1','-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-I'+str(EMU),'-I'+str(EMU/'asmjit/src'),
    'emulator.cpp','-Wl,--start-group',LIB/'dsp56kEmu/libdsp56kEmu.a',LIB/'dsp56kBase/libdsp56kBase.a',
    LIB/'asmjit/libasmjit.a',LIB/'vtuneSdk/libvtuneSdk.a','-Wl,--end-group','-lwinmm','-o','emulator.exe'])
print(run('dsp-validation',[HERE/'emulator.exe']).decode())
