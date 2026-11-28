"""Build a separate relocated voice: frozen sine snapshot + SAW_SQUARE-next."""
from pathlib import Path
import hashlib
import json
import os
import re
import subprocess
import sys
import argparse

SOURCE=Path(__file__).resolve().parent
ROOT=SOURCE.parents[2]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--panel-out',type=Path)
args=parser.parse_args()
HERE=args.panel_out.resolve() if args.panel_out else SOURCE
HERE.mkdir(parents=True,exist_ok=True)
TOOLS=Path(os.environ['ACHCHID_DSP_SDK'])
EMU=ROOT/'dsp56300/source';LIB=ROOT/'emulator-build-win/source'
optimized=True
SNAPSHOT=SOURCE/'snapshot'
print('Source snapshot: '+SNAPSHOT.name,flush=True)
env=os.environ.copy();env['PATH']=str(TOOLS)+';C:/msys64/mingw64/bin;'+env['PATH']
env['G563_EXEC_PREFIX']=str(TOOLS)+os.sep

def run(name,args):
    r=subprocess.run([str(a) for a in args],cwd=HERE,env=env,stdout=subprocess.PIPE,
                     stderr=subprocess.STDOUT,timeout=120)
    (HERE/(name+'.log')).write_bytes(r.stdout)
    print(f'{name}: exit {r.returncode}',flush=True)
    if r.returncode:
        print(r.stdout.decode(errors='replace'));raise SystemExit(r.returncode)
    return r.stdout

for name,digest in json.loads((SOURCE/(SNAPSHOT.name+'-sha256.json')).read_text()).items():
    assert hashlib.sha256((SNAPSHOT/name).read_bytes()).hexdigest()==digest,name
(HERE/'selected_fixtures.h').write_text(''.join(f'#include "{(SNAPSHOT/name).as_posix()}"\n'
    for name in ('fixtures.h','swarm_fixtures.h','analog_fixtures.h')))

common=[TOOLS/'g563c.exe','-I'+str(TOOLS/'include'),'-I'+str(SNAPSHOT),
        '-I'+str(SNAPSHOT/'sawsquare-next'),'-I'+str(ROOT/'achchid-target'),'-I'+str(HERE/'native-events'),
        '-B'+str(TOOLS/'lib')+os.sep,'-fno-strength-reduce']
if args.panel_out:common+=['-DACH_PANEL','-DACH_PANEL_FIXED','-I'+str(SOURCE.parent/'panel-stream')]
objects=['wrapper','csaw','swarm','analog','sawsquare_next','midi','events','pitch','swarm_native']
sources=[('wrapper',SOURCE/'wrapper.c')]+[(name,SNAPSHOT/(name+'.c')) for name in ('csaw','swarm','analog')]+[
        ('sawsquare_next',SNAPSHOT/'sawsquare-next/sawsquare.c'),('midi',ROOT/'achchid-target/midi_mono.c'),('events',HERE/'native-events/events.c'),('pitch',ROOT/'achchid-target/native-pitch/pitch.c')]
if args.panel_out:
    sources += [('panel',ROOT/'achchid-target/panel.c'),('physical_panel',ROOT/'achchid-target/pitchfactor_panel.c'),
                ('panel_events',SOURCE.parent/'panel-stream/panel_events.c')]
    objects+=['panel','physical_panel','panel_events']
for name,path in sources:
    run(name+'-compile',common+['-c',path,'-o',name+'.cln'])
log=run('swarm-assemble',[TOOLS/'asm56300.exe','-B','swarm_native.cln','--',SNAPSHOT/'fastmath/swarm_advance.asm'])
if b'WARNING' in log:raise SystemExit('Native swarm warning')
extra=[]
if optimized:
    log=run('sine-assemble',[TOOLS/'asm56300.exe','-B','sine_native.cln','--',SNAPSHOT/'fastmath/sine_kernel.asm'])
    if b'WARNING' in log:raise SystemExit('Native sine warning')
    extra=['sine_native.cln']
run('link',[TOOLS/'dsplnk.exe','-bvoice.cld','-mvoice.map','-op:40a000','-oy:418000',
    *[name+'.cln' for name in objects],*extra,'-l'+str(TOOLS/'lib/lib563cy.clb')])
(HERE/'voice.lod').write_bytes(run('lod',[TOOLS/'cldlod.exe','voice.cld']))

# Derive every range from the relocated LOD rather than assuming source layout.
records=[];symbols={};active=None
for line in (HERE/'voice.lod').read_text().splitlines():
    if line.startswith('_DATA '):
        _,space,origin=line.split();active=[space,int(origin,16),[]];records.append(active)
    elif line.startswith('_BLOCKDATA '):
        _,space,origin,count,value=line.split();active=None
        records.append([space,int(origin,16),[int(value,16)]*int(count,16)])
    elif line.startswith('_SYMBOL '):active=None;symbol_space=line.split()[1]
    elif line.startswith('_'):active=None
    elif active is not None:active[2].extend(int(word,16) for word in line.split())
    elif re.match(r'^F\w+\s+I\s+[0-9A-Fa-f]+$',line.strip()):
        label,_,value=line.split();symbols[label]=[symbol_space,int(value,16)]
assert symbols['Fresident_braids_entry'][0]=='P'
assert all(space in ('P','Y') for space,_,_ in records)
assert min(start for space,start,_ in records if space=='P')==0x40a000
assert min(start for space,start,_ in records if space=='Y')==0x418000
p_end=max(start+len(words) for space,start,words in records if space=='P')
y_end=max(start+len(words) for space,start,words in records if space=='Y')
stack=0x1000
bridge=(p_end+0xfff)&~0xfff
layout={'entry':symbols['Fresident_braids_entry'][1],'p_start':0x40a000,'p_end':p_end,'y_start':0x418000,'y_end':y_end,
        'stack':stack,'stack_words':0x800,'caller':bridge,'bridge':bridge+0x100,
        'init_caller':bridge+0x300,'init':bridge+0x400,'save':0x3f000,
        'command':0x3f0f0,'result':0x3f0f1,'native_stack':0x3e000,'symbols':symbols}
layout['source_snapshot']='snapshot-sine-kernel + sawsquare-next + MIDI BassBot simple'
bss=[]
for line in (HERE/'voice.lod').read_text().splitlines():
    if line.startswith('_BLOCKDATA '):
        _,space,origin,count,value=line.split();assert space=='Y'
        bss.append([int(origin,16),int(count,16),int(value,16)])
layout['bss']=bss
(HERE/'layout.json').write_text(json.dumps(layout,indent=2)+'\n')
header='// Generated from the actual link, all addresses are emulation allocations.\n'
for name,value in layout.items():
    if isinstance(value,int):header+=f'constexpr unsigned location_{name}=0x{value:x};\n'
for name in ('Fresident_request','Fresident_sync','Fresident_output','Fresident_patch','Fresident_rx','Fresident_rx_write','Fresident_rx_read','Fresident_rx_fault','Fresident_stats','Fach_events_initial_x2'):
    header+=f'constexpr unsigned location_{name}=0x{symbols[name][1]:x};\n'
(HERE/'layout.h').write_text(header)

regs=['a0','a1','a2','b0','b1','b2','x0','x1','y0','y1']
regs += [f'{kind}{i}' for kind in ('r','n','m') for i in range(8)]+['la','lc','sr']
asm=f'        org p:${bridge:x}\n        jsr >${bridge+0x100:x}\n        nop\n'
asm+=f'        org p:${bridge+0x100:x}\n'
for i,reg in enumerate(regs):asm+=f'        move {reg},x:>${layout["save"]+i:x}\n'
asm+='        move #>$300,sr\n'
for i in range(8):asm+=f'        move #>$ffffff,m{i}\n'
asm+=f'        move #>${stack:x},r6\n        move x:>${layout["command"]:x},a\n'
asm+=f'        jsr >${layout["entry"]:x}\n'
asm+=f'        move a1,x:>${layout["result"]:x}\n'
for i,reg in enumerate(regs):asm+=f'        move x:>${layout["save"]+i:x},{reg}\n'
asm+='        nop\n        rts\n'
asm+=f'        org p:${bridge+0x300:x}\n        jsr >${bridge+0x400:x}\n        nop\n'
asm+=f'        org p:${bridge+0x400:x}\n'
for i,(start,count,value) in enumerate(bss):
    asm+=f'        move #>${start:x},r0\n        move #>${value:x},a\n'
    asm+=f'        do #{count},clear_{i}_done\n        move a1,y:(r0)+\nclear_{i}_done\n        nop\n'
asm+='        rts\n        end\n'
(HERE/'bridge.asm').write_text(asm)
log=run('bridge-assemble',[TOOLS/'asm56300.exe','-B','bridge.cld','--','bridge.asm'])
if b'WARNING' in log:raise SystemExit('Bridge assembler warning')
(HERE/'bridge.lod').write_bytes(run('bridge-lod',[TOOLS/'cldlod.exe','bridge.cld']))
print('Voice and bridge linked; dynamic stream validation is run by build_stream.py',flush=True)
