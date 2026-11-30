"""Compile/run the combined foreground UI/audio/MIDI test, never a pedal upload."""
from pathlib import Path
import json,os,subprocess
H=Path(__file__).resolve().parent
ROOT=H.parents[2]
EMU=ROOT/'dsp56300/source'
LIB=ROOT/'emulator-build-win/source'
MUTABLE=ROOT.parent/'chipnomad_lib/external/mutable'
reference_sources=[MUTABLE/'braids'/name for name in (
    'analog_oscillator.cc','digital_oscillator.cc','macro_oscillator.cc','resources.cc')]
reference_sources.append(MUTABLE/'stmlib/utils/random.cc')
layout=json.loads((H/'layout.json').read_text());symbols=layout['symbols']
(H/'runtime_layout.h').write_text(''.join(f'constexpr unsigned {name}=0x{symbols[name][1]:x};\n'
    for name in ('Fresident_stats','Fresident_rx_fault','Fresident_panel','Fresident_panel_words',
                 'Fresident_patch','Fresident_request','Fresident_panel_adc','Fresident_panel_scan',
                 'Fresident_braids_entry','Fresident_output','Fresident_sync',
                 'Fach_swarm_init','Fach_swarm_strike','Fach_swarm_render','Fswarm',
                 'Fresident_audio_output_under','Fresident_audio_pcm_under'))+
    f'constexpr unsigned DataEnd=0x{layout["y_end"]:x};\n')
env=os.environ.copy();env['PATH']='C:/msys64/mingw64/bin;'+env['PATH']
def run(name,command):
    p=subprocess.run(list(map(str,command)),cwd=H,env=env,stdout=subprocess.PIPE,
                     stderr=subprocess.STDOUT,timeout=300)
    (H/(name+'.log')).write_bytes(p.stdout)
    print(name+': exit '+str(p.returncode),flush=True)
    if p.returncode:print(p.stdout.decode(errors='replace'));raise SystemExit(p.returncode)
    return p.stdout
compiler=['C:/msys64/mingw64/bin/g++.exe','-std=c++17','-O2',
    '-fconstexpr-loop-limit=10000000','-DDSP56K_FORCE_INTERPRETER=1',
    '-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-I'+str(EMU),'-I'+str(EMU/'asmjit/src')]
target=ROOT/'achchid-target'
host=['C:/msys64/mingw64/bin/gcc.exe','-O2','-std=c89','-Wall','-Wextra','-Werror',
      '-DACH_HOST','-DACH_PANEL_FIXED','-I'+str(H),'-I'+str(target),'-I'+str(H/'native-events')]
objects=[]
for name,path in [
    ('panel_events',H/'panel_events.c'),('events',H/'native-events/events.c'),
    ('panel',target/'panel.c'),('control',target/'open303_control.c'),('filter',target/'tb303_filter.c'),
    ('pitch',target/'native-pitch/pitch.c')]:
    run(name+'-host',host+['-c',path,'-o',name+'.o']);objects.append(name+'.o')
run('controls-build',['C:/msys64/mingw64/bin/g++.exe','-O2','-std=c++17','-DACH_HOST',
    '-I'+str(target),'-I'+str(H/'native-events'),'test_controls.cpp',*objects,'-o','test_controls.exe'])
print(run('controls-validation',[H/'test_controls.exe']).decode())
run('timers-build',compiler+['-I'+str(EMU/'dsp56kEmu'),'-c',
    H.parent/'placed-stream/timers_synchronized.cpp','-o','timers.o'])
memory_source=(EMU/'dsp56kEmu/memory.cpp').read_text()
marker='\tvoid Memory::memTranslateAddress(EMemArea& _area, const TWord& _addr) const\n\t{'
assert memory_source.count(marker)==1
memory_source=memory_source.replace(marker,
    '\tbool panelSeparateExternalY = false;\n'+marker+
    '\n\t\tif(panelSeparateExternalY && _area == MemArea_Y)\n\t\t\treturn;')
(H/'memory_panel.cpp').write_text(memory_source)
run('memory-build',compiler+['-D_DEBUG','-I'+str(EMU/'dsp56kEmu'),
    '-c',H/'memory_panel.cpp','-o','trace_memory.o'])
reference_objects=[]
for source in reference_sources:
    obj='reference_'+source.stem+'.o'
    run('reference-'+source.stem,compiler+['-fwrapv','-I'+str(MUTABLE),'-c',source,'-o',obj])
    reference_objects.append(obj)
run('verify-build',compiler+['-I'+str(MUTABLE),'verify.cpp','timers.o','trace_memory.o',
    *reference_objects,'-Wl,--start-group',
    *[LIB/path for path in ('dsp56kEmu/libdsp56kEmu.a','dsp56kBase/libdsp56kBase.a',
                           'asmjit/libasmjit.a','vtuneSdk/libvtuneSdk.a')],
    '-Wl,--end-group','-lwinmm','-o','verify.exe'])
for name,args in [('verify',[]),('shifted',['--shifted']),('aliased',['--aliased']),
                  ('swarm-reference',['--swarm-reference']),
                  ('diagnostic-ui',['--diagnostic-ui']),('audio-starvation',['--audio-starvation'])]:
    output=run(name+'-validation',[H/'verify.exe',*args]).decode()
    print('\n'.join(line for line in output.splitlines()
                    if line.startswith(('UI frames=','PASS:','303 audio'))))
