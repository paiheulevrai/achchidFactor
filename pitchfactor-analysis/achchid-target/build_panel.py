"""Build/run the same logical panel tests natively and as real DSP56300 code."""
from pathlib import Path
import os
import subprocess

HERE = Path(__file__).resolve().parent
TOOLS = Path(os.environ['ACHCHID_DSP_SDK'])
EMU = HERE.parent / 'dsp56300/source'
LIB = HERE.parent / 'emulator-build-win/source'
env = os.environ.copy()
env['PATH'] = str(TOOLS) + ';C:/msys64/mingw64/bin;' + env['PATH']
env['G563_EXEC_PREFIX'] = str(TOOLS) + os.sep

def run(name, command):
    r = subprocess.run(command, cwd=HERE, env=env, stdout=subprocess.PIPE,
                       stderr=subprocess.STDOUT, timeout=60)
    (HERE / (name + '.log')).write_bytes(r.stdout)
    print(f'{name}: exit {r.returncode}', flush=True)
    if r.returncode:
        print(r.stdout.decode(errors='replace'))
        raise SystemExit(r.returncode)
    return r.stdout

run('panel-host-build', ['C:/msys64/mingw64/bin/gcc.exe', '-std=c89', '-pedantic',
    '-Wall', '-Wextra', '-Werror', '-O2', '-DACH_HOST', 'panel.c', 'pitchfactor_panel.c', 'midi_mono.c', 'panel_test.c', '-o', 'panel_test.exe'])
print(run('panel-host-validation', [str(HERE / 'panel_test.exe')]).decode())
run('panel-dsp-build', [str(TOOLS / 'g563c.exe'), '-I' + str(TOOLS / 'include'),
    '-B' + str(TOOLS / 'lib') + os.sep, '-fno-strength-reduce', 'panel.c', 'pitchfactor_panel.c', 'midi_mono.c', 'panel_test.c', '-o', 'panel.cld'])
lod = run('panel-dsp-lod', [str(TOOLS / 'cldlod.exe'), 'panel.cld'])
(HERE / 'panel.lod').write_bytes(lod)
run('panel-emulator-build', ['C:/msys64/mingw64/bin/g++.exe', '-std=c++17', '-O2',
    '-fconstexpr-loop-limit=10000000', '-DDSP56K_FORCE_INTERPRETER=1', '-DDSP56300_DEBUGGER=0',
    '-DASMJIT_STATIC', '-I' + str(EMU), '-I' + str(EMU / 'asmjit/src'), 'panel_emulator.cpp',
    '-Wl,--start-group', str(LIB / 'dsp56kEmu/libdsp56kEmu.a'), str(LIB / 'dsp56kBase/libdsp56kBase.a'),
    str(LIB / 'asmjit/libasmjit.a'), str(LIB / 'vtuneSdk/libvtuneSdk.a'), '-Wl,--end-group',
    '-lwinmm', '-o', 'panel_emulator.exe'])
print(run('panel-dsp-validation', [str(HERE / 'panel_emulator.exe')]).decode())
