"""Verify the actual Open303 tables/interpolator as native DSP instructions."""
from pathlib import Path
import os
import subprocess

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
SOURCES = ROOT/'chipnomad_lib/external/open303/Source/DSPCode'
TOOLS = Path(os.environ['ACHCHID_DSP_SDK'])
EMU = HERE.parent/'dsp56300/source'
LIB = HERE.parent/'emulator-build-win/source'
env = os.environ.copy()
env['PATH'] = str(TOOLS)+';C:/msys64/mingw64/bin;'+env['PATH']

def run(name,command):
    r = subprocess.run(command,cwd=HERE,env=env,stdout=subprocess.PIPE,
                       stderr=subprocess.STDOUT,timeout=120)
    (HERE/(name+'.log')).write_bytes(r.stdout)
    print(f'{name}: exit {r.returncode}',flush=True)
    if r.returncode:
        print(r.stdout.decode(errors='replace'))
        raise SystemExit(r.returncode)
    return r.stdout

log = run('oscillator-assemble',[str(TOOLS/'asm56300.exe'),'-B','oscillator_native.cld','--','oscillator_native.asm'])
if b'WARNING --- Pipeline stall' in log:
    raise SystemExit('Pipeline stalls remain: inspect oscillator-assemble.log')
(HERE/'oscillator_native.lod').write_bytes(run('oscillator-lod',[str(TOOLS/'cldlod.exe'),'oscillator_native.cld']))
# Same isolated upstream bounds fix as the full host reference.
original = (SOURCES/'rosic_MipMappedWaveTable.cpp').read_text()
old = 'for(int i=0; i<(tableLength+4); i++)'
assert original.count(old)==1
patched = HERE/'oscillator_reference_wavetable.cpp'
patched.write_text(original.replace(old,'for(int i=0; i<tableLength; i++)'))
cpp = [patched, *[SOURCES/n for n in ('rosic_BlendOscillator.cpp',
    'rosic_FourierTransformerRadix2.cpp','rosic_NumberManipulations.cpp','rosic_Complex.cpp')]]
run('oscillator-build',['C:/msys64/mingw64/bin/g++.exe','-std=c++17','-O2',
    '-fno-strict-aliasing','-fconstexpr-loop-limit=10000000',
    '-DDSP56K_FORCE_INTERPRETER=1','-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC',
    '-I'+str(EMU),'-I'+str(EMU/'asmjit/src'),'-I'+str(SOURCES),
    'oscillator_native_test.cpp',*map(str,cpp),'-Wl,--start-group',
    str(LIB/'dsp56kEmu/libdsp56kEmu.a'),str(LIB/'dsp56kBase/libdsp56kBase.a'),
    str(LIB/'asmjit/libasmjit.a'),str(LIB/'vtuneSdk/libvtuneSdk.a'),
    '-Wl,--end-group','-lwinmm','-o','oscillator_native_test.exe'])
print(run('oscillator-validation',[str(HERE/'oscillator_native_test.exe')]).decode())
