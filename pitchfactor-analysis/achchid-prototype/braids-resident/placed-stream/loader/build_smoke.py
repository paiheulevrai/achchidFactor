"""Compile/run a cold-Flash-only interpreter smoke test; no hardware I/O."""
from pathlib import Path
import argparse,hashlib,json,os,subprocess
SOURCE=Path(__file__).resolve().parent;R=SOURCE.parents[3]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--dir',type=Path,default=SOURCE,help='Generated loader directory to validate')
H=parser.parse_args().dir.resolve()
E=R/'dsp56300/source';L=R/'emulator-build-win/source'
manifest=json.loads((H/'manifest.json').read_text())
def lod(path):
    rows={};space=None;address=0
    for line in path.read_text().splitlines():
        if line.startswith('_DATA '):
            _,space,a=line.split();address=int(a,16)
        elif line.startswith('_BLOCKDATA '):
            _,s,a,n,w=line.split();rows.update({(s,int(a,16)+i):int(w,16) for i in range(int(n,16))});space=None
        elif line.startswith('_'):space=None
        elif space:
            for w in line.split():rows[space,address]=int(w,16);address+=1
    return rows
for path,sha in manifest['input_sha256'].items():
    assert hashlib.sha256(Path(path).read_bytes()).hexdigest()==sha,path
for name,sha in manifest['output_sha256'].items():
    assert hashlib.sha256((H/name).read_bytes()).hexdigest()==sha,name
initial_path=next(Path(p) for p in manifest['input_sha256'] if Path(p).name=='initial-data.json')
initial=json.loads(initial_path.read_text())
assert next(w for s,a,w in initial if s=='X' and a==0x500)==0
stub=lod(H/'loader.lod')
signature=[0x56f400,0,0,0x547000,0x500]
matches=[a for s,a in stub if all(stub.get(('P',a+i))==w for i,w in enumerate(signature))]
assert len(matches)==1
code={};loaded={}
parent_path=next(Path(p) for p,sha in manifest['input_sha256'].items() if sha==manifest['parent_manifest_sha256'])
parent=json.loads(parent_path.read_text())
for row in parent['segments']:
    image=lod(parent_path.parent/row['file'])
    loaded.update(image)
    code.update({k:w for k,w in image.items() if k[0]=='P'})
code.update(lod(H/'bridge_boot.lod'))
loaded.update(lod(H/'bridge_boot.lod'))
loaded.update({(s,a):w for s,a,w in initial})
header=['#pragma once',f'constexpr unsigned coldEntry=0x{manifest["entry"]:x};',
        f'constexpr unsigned initialReady=0x{matches[0]:x};',
        'struct ExpectedWord {unsigned space,address,word;};',
        'static const ExpectedWord expectedInitial[]={']
header += [f'{{{0 if s=="X" else 1},0x{a:x},0x{w:x}}},' for s,a,w in initial]
header+=['};','static const ExpectedWord expectedCode[]={']
header += [f'{{2,0x{a:x},0x{w:x}}},' for (s,a),w in sorted(code.items())]
header+=['};']
header+=['static const ExpectedWord expectedLoaded[]={']
header += [f'{{{0 if s=="X" else 1 if s=="Y" else 2},0x{a:x},0x{w:x}}},'
           for (s,a),w in sorted(loaded.items())]
header+=['};']
for name in ['Fresident_rx_write','Fresident_rx_read','Fresident_rx_fault','Fresident_stats']:
    header.append(f'constexpr unsigned {name}=0x{parent["physical_layout"]["symbols"][name][1]:x};')
(H/'boot_expected.h').write_text('\n'.join(header)+'\n')
env=os.environ.copy();env['PATH']='C:/msys64/mingw64/bin;'+env['PATH']
def run(name,args):
    p=subprocess.run(list(map(str,args)),cwd=H,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=300)
    (H/name).write_bytes(p.stdout);print(f'{name}: exit {p.returncode}',flush=True)
    if p.returncode:print(p.stdout.decode(errors='replace'));raise SystemExit(p.returncode)
compiler=['C:/msys64/mingw64/bin/g++.exe','-std=c++17','-O2','-fconstexpr-loop-limit=10000000',
          '-DDSP56K_FORCE_INTERPRETER=1','-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC',
          '-I'+str(E),'-I'+str(E/'asmjit/src'),'-I'+str(H)]
# Keep the parent's countdown-synchronization model local to this executable.
run('smoke-timers-build.log',compiler+['-I'+str(E/'dsp56kEmu'),'-c',SOURCE.parent/'timers_synchronized.cpp','-o','smoke_timers.o'])
run('smoke-build.log',compiler+[SOURCE/'verify_boot.cpp','smoke_timers.o','-Wl,--start-group',
    *[L/p for p in ['dsp56kEmu/libdsp56kEmu.a','dsp56kBase/libdsp56kBase.a','asmjit/libasmjit.a','vtuneSdk/libvtuneSdk.a']],
    '-Wl,--end-group','-lwinmm','-o','verify_boot.exe'])
run('smoke-validation.log',[H/'verify_boot.exe'])
print((H/'smoke-validation.log').read_text())
