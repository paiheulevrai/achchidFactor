"""Rebuild and verify an offline UI BAM. Never opens a device or runs an updater."""
from pathlib import Path
import hashlib
import json
import os
import re
import subprocess
import sys

H=Path(__file__).resolve().parent
BASE=H.parent/'placed-stream'
ROOT=H.parents[2]
stage=H/'loader/app-window'
out=H/'candidate'
env=os.environ.copy()
env['PATH']='C:/msys64/mingw64/bin;'+env['PATH']


def run(name,command):
    p=subprocess.run(list(map(str,command)),cwd=H,env=env,stdout=subprocess.PIPE,
                     stderr=subprocess.STDOUT,timeout=600)
    (H/(name+'.log')).write_bytes(p.stdout)
    print(p.stdout.decode(errors='replace'),end='',flush=True)
    if p.returncode:
        raise SystemExit(p.returncode)


run('release-panel',[sys.executable,ROOT/'achchid-target/build_panel.py'])
run('release-build',[sys.executable,H/'build.py'])
run('release-runtime',[sys.executable,H/'validate.py'])
run('release-codec',[sys.executable,BASE/'loader/word_lz.py'])
run('release-loader',[sys.executable,BASE/'loader/build.py',
    '--manifest',H/'manifest.json','--initial-data',H/'initial-data.json',
    '--out',stage,'--stub','0xd2d000','--payload','0xd2e000',
    '--bank-end','0xd3fd7b','--compress'])
run('release-smoke',[sys.executable,BASE/'loader/build_smoke.py','--dir',stage])
run('release-package',[sys.executable,BASE/'package_candidate.py','--stage',stage,'--out',out])

sys.path.insert(0,str(ROOT))
from inspect_bam import parse
candidate=out/'aChChid-PitchFactor-lab.bam'
data=candidate.read_bytes()
metadata,components=parse(data)
manifest=json.loads((out/'manifest.json').read_text())
assert metadata['sha256']==manifest['candidate_sha256']
assert components[1]==(out/'component-01.bin').read_bytes()

source=(H/'verify.cpp').read_text()
header=(stage/'boot_expected.h').read_text()
(out/'loaded_expected.h').write_text('\n'.join(line for line in header.splitlines()
    if not line.startswith('constexpr unsigned Fresident_'))+'\n')
source=source.replace('#include "runtime_layout.h"',
    '#include "runtime_layout.h"\n#include "loaded_expected.h"\n#include <fstream>\n#include <iterator>')
old='  assert(memory.loadOMF("loader/cold.lod"));'
assert source.count(old)==1
source=source.replace(old,'''  std::ifstream file("candidate/component-01.bin",std::ios::binary);assert(file);
  std::vector<unsigned char> firmware((std::istreambuf_iterator<char>(file)),{});
  assert(firmware.size()==0x90000);
  for(unsigned i=0;i<firmware.size();i+=3)
    memory.set(MemArea_P,0xd10000+i/3,firmware[i]|(firmware[i+1]<<8)|(firmware[i+2]<<16));
  assert(memory.get(MemArea_P,0xd25318)==coldEntry);
  bool verifiedLoad=false;''')
assert source.count('dsp.setPC(0xd80000);')==1
source=source.replace('dsp.setPC(0xd80000);','dsp.setPC(0xd10000);')
marker='    dsp.exec();px.getTimers().exec();'
assert source.count(marker)==1
source=source.replace(marker,'''    if(dsp.getPC().toWord()==initialReady) {
      for(const auto& w:expectedLoaded) {
        EMemArea area=w.space==0 ? MemArea_X : w.space==1 ? MemArea_Y : MemArea_P;
        if(memory.get(area,w.address)!=w.word) {
          std::printf("FAIL decoded space=%u address=%x expected=%x actual=%x\\n",
              w.space,w.address,w.word,memory.get(area,w.address));std::fflush(stdout);
          std::abort();
        }
      }
      verifiedLoad=true;
    }
'''+marker)
source=source.replace('  capture=true;','  assert(verifiedLoad);\n  capture=true;')
source=source.replace('  std::printf("PASS: %u Saw Swarm PCM samples',
    '  std::printf("PASS original CRT + packaged BAM: %zu exact decoded words\\n",std::size(expectedLoaded));\n'
    '  std::printf("PASS: %u Saw Swarm PCM samples')
(out/'verify_image.cpp').write_text(source)
EMU=ROOT/'dsp56300/source'
LIB=ROOT/'emulator-build-win/source'
MUTABLE=ROOT.parent/'chipnomad_lib/external/mutable'
run('release-image-build',['C:/msys64/mingw64/bin/g++.exe','-std=c++17','-O2',
    '-fconstexpr-loop-limit=10000000','-DDSP56K_FORCE_INTERPRETER=1',
    '-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-I'+str(EMU),
    '-I'+str(EMU/'asmjit/src'),'-I'+str(H),'-I'+str(stage),'-I'+str(MUTABLE),
    out/'verify_image.cpp',H/'timers.o',H/'trace_memory.o',
    *[H/('reference_'+name+'.o') for name in (
        'analog_oscillator','digital_oscillator','macro_oscillator','resources','random')],
    '-Wl,--start-group',
    *[LIB/path for path in ('dsp56kEmu/libdsp56kEmu.a','dsp56kBase/libdsp56kBase.a',
                           'asmjit/libasmjit.a','vtuneSdk/libvtuneSdk.a')],
    '-Wl,--end-group','-lwinmm','-o',out/'verify_image.exe'])
results=[]
decoded_count=None
run('release-reject-all-shared',[out/'verify_image.exe','--reject-all-shared'])
for name in ('diagnostic-ui','audio-starvation'):
    run('release-image-'+name,[out/'verify_image.exe','--'+name])
run('release-image-swarm-reference',[out/'verify_image.exe','--swarm-reference'])
swarm_log=H/'release-image-swarm-reference.log'
swarm_text=swarm_log.read_text()
swarm_pcm=re.search(r'PASS: (\d+) Saw Swarm PCM samples exactly match original C\+\+',swarm_text)
swarm_audio=re.search(r'UI frames=(\d+) decoded=(\d+)/(\d+).*PCMunder=(\d+) outputUnder=(\d+)',swarm_text)
swarm_decode=re.search(r'packaged BAM: (\d+) exact decoded words',swarm_text)
assert swarm_pcm and swarm_audio and swarm_decode
swarm_frames,swarm_received,swarm_expected,pcm_underruns,output_underruns=map(int,swarm_audio.groups())
assert int(swarm_pcm[1])>90000 and swarm_frames>=103200
assert swarm_received==swarm_expected==582 and pcm_underruns==output_underruns==0
for name,args in [('normal',[]),('shifted',['--shifted']),('aliased',['--aliased']),
                  ('cold-px-shared',['--cold-px-shared'])]:
    run('release-image-'+name,[out/'verify_image.exe',*args])
    log=H/('release-image-'+name+'.log')
    match=re.search(r'packaged BAM: (\d+) exact decoded words',log.read_text())
    assert match
    count=int(match[1])
    assert decoded_count is None or decoded_count==count
    decoded_count=count
    results.append({'case':name,'log_sha256':hashlib.sha256(log.read_bytes()).hexdigest()})
assert hashlib.sha256(candidate.read_bytes()).hexdigest()==manifest['candidate_sha256']
assert (out/'component-01.bin').read_bytes()==components[1]
assert int(swarm_decode[1])==decoded_count
(out/'validation-results.json').write_text(json.dumps({
    'candidate_sha256':manifest['candidate_sha256'],
    'original_crt':True,'exact_decoded_words':decoded_count,'cases':results,
    'instruction_cache':{
        'enabled_after_program_load':True,'boot_and_runtime_c_entries_checked':True,
        'hardware_performance_verified':False},
    'audio_diagnostics':{
        'display':'OxxxPxx; output saturates at 999, PCM at 99; nonzero counters override normal text',
        'logs_sha256':{name:hashlib.sha256((H/('release-image-'+name+'.log')).read_bytes()).hexdigest()
                       for name in ('diagnostic-ui','audio-starvation')},
        'starvation_test_cycles_per_slot':1000,'normal_test_cycles_per_slot':1458,
        'hardware_timing_measured':False},
    'swarm_reference':{
        'case':'swarm-reference','log_sha256':hashlib.sha256(swarm_log.read_bytes()).hexdigest(),
        'exact_pcm_samples':int(swarm_pcm[1]),'frames':swarm_frames,
        'received_midi_bytes':swarm_received,'expected_midi_bytes':swarm_expected,
        'pcm_underruns':pcm_underruns,'output_underruns':output_underruns,
        'reference':'unchanged Mutable Instruments Braids C++ MacroOscillator'},
    'external_alias_test':'all_shared_after_init_and_px_shared_y_separate_from_reset',
    'external_alias_from_reset_verified':'P/X shared; Y distinct',
    'all_shared_from_reset':'rejected: original resident Y clear erases executing P code',
    'all_shared_negative_log_sha256':hashlib.sha256(
        (H/'release-reject-all-shared.log').read_bytes()).hexdigest(),
    'hardware_tested':False,'device_transfer_performed':False},indent=2)+'\n')
print('PASS verified UI BAM: '+str(candidate),flush=True)
print('SHA256 '+manifest['candidate_sha256'],flush=True)
