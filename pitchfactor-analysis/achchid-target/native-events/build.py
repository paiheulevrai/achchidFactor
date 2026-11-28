"""Fixed event patches: primary host control oracle and actual DSP C89 code."""
from pathlib import Path
import os,subprocess,sys
HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
TOOLS=Path(os.environ['ACHCHID_DSP_SDK'])
EMU=ROOT/'dsp56300/source';LIB=ROOT/'emulator-build-win/source'
env=os.environ.copy();env['PATH']=str(TOOLS)+';C:/msys64/mingw64/bin;'+env['PATH']
env['G563_EXEC_PREFIX']=str(TOOLS)+os.sep
def run(name,args):
    r=subprocess.run([str(a) for a in args],cwd=HERE,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=240)
    (HERE/(name+'.log')).write_bytes(r.stdout)
    print(name+': exit '+str(r.returncode),flush=True)
    if r.returncode:
        print(r.stdout.decode(errors='replace'));raise SystemExit(r.returncode)
    return r.stdout
common=['-std=c++17','-O2','-DACH_HOST','-fconstexpr-loop-limit=10000000',
        '-DDSP56K_FORCE_INTERPRETER=1','-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC',
        '-I'+str(EMU),'-I'+str(EMU/'asmjit/src')]
libs=['-Wl,--start-group',LIB/'dsp56kEmu/libdsp56kEmu.a',LIB/'dsp56kBase/libdsp56kBase.a',
      LIB/'asmjit/libasmjit.a',LIB/'vtuneSdk/libvtuneSdk.a','-Wl,--end-group','-lwinmm']
run('oracle-control-build',['C:/msys64/mingw64/bin/gcc.exe','-std=c89','-O2','-c',HERE.parent/'open303_control.c','-o','oracle_control.o'])
run('oracle-filter-build',['C:/msys64/mingw64/bin/gcc.exe','-std=c89','-O2','-c',HERE.parent/'tb303_filter.c','-o','oracle_filter.o'])
run('generator-build',['C:/msys64/mingw64/bin/g++.exe',*common,'generate.cpp','oracle_control.o','oracle_filter.o',*libs,'-o','generate.exe'])
(HERE/'constants.h').write_bytes(run('generator',[HERE/'generate.exe']))
for name,path in [('events','events.c'),('pitch',HERE.parent/'native-pitch/pitch.c')]:
    run(name+'-host-build',['C:/msys64/mingw64/bin/gcc.exe','-std=c89','-pedantic','-Wall','-Wextra','-Werror','-O2','-DACH_HOST','-c',path,'-o',name+'_host.o'])
run('host-test-build',['C:/msys64/mingw64/bin/g++.exe',*common,'host_test.cpp','events_host.o','pitch_host.o','oracle_control.o','oracle_filter.o',*libs,'-o','host_test.exe'])
print(run('host-validation',[HERE/'host_test.exe']).decode(),flush=True)
# Keep all compiler intermediates local, reuse the proven source and generated table unchanged.
(HERE/'pitch_source.c').write_text((HERE.parent/'native-pitch/pitch.c').read_text().replace('"pitch.h"','"../native-pitch/pitch.h"').replace('"tables.h"','"../native-pitch/tables.h"'))
run('dsp-build',[TOOLS/'g563c.exe','-I'+str(TOOLS/'include'),'-B'+str(TOOLS/'lib')+os.sep,
    '-fno-strength-reduce','events.c','pitch_source.c','target_test.c','-o','events.cld'])
(HERE/'events.lod').write_bytes(run('dsp-lod',[TOOLS/'cldlod.exe','events.cld']))
run('emulator-build',['C:/msys64/mingw64/bin/g++.exe',*common,'emulator.cpp','events_host.o','pitch_host.o','oracle_control.o','oracle_filter.o',*libs,'-o','emulator.exe'])
print(run('dsp-validation',[HERE/'emulator.exe']).decode(),flush=True)
