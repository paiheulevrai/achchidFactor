"""Generate an offline candidate cold loader and Flash-addressed payload.

No device I/O. D80000/D81000 are DSP candidate addresses, NOT BAM offsets.
"""
from pathlib import Path
import argparse
import hashlib
import json
import os
import re
import subprocess
import word_lz

HERE=Path(__file__).resolve().parent
PARENT=HERE.parent
ROOT=HERE.parents[3]
TOOLS=Path(os.environ['ACHCHID_DSP_SDK'])
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--manifest',type=Path,default=PARENT/'manifest.json')
parser.add_argument('--initial-data',type=Path,default=PARENT/'initial-data.json')
parser.add_argument('--out',type=Path,default=HERE)
parser.add_argument('--stub',type=lambda s:int(s,0),default=0xd80000)
parser.add_argument('--payload',type=lambda s:int(s,0),default=0xd81000)
parser.add_argument('--bank-end',type=lambda s:int(s,0),default=0xdc0000)
parser.add_argument('--compress',action='store_true',help='Lossless word LZ, decoded only during boot')
args=parser.parse_args()
OUT=args.out.resolve();OUT.mkdir(parents=True,exist_ok=True)
env=os.environ.copy();env['PATH']=str(TOOLS)+';'+env['PATH']
STUB=args.stub;PAYLOAD=args.payload;BANK_END=args.bank_end;BOOT_BRIDGE=0xb00
if not 0xd00000<=STUB<PAYLOAD<BANK_END<=0xe00000:
    parser.error('Require D00000 <= stub < payload < bank-end <= E00000')

def fail(message):
    raise SystemExit(message)

def digest(data):
    return hashlib.sha256(data).hexdigest()

def lod_words(path):
    result={};space=None;address=0
    for line in path.read_text().splitlines():
        if line.startswith('_DATA '):
            _,space,origin=line.split();address=int(origin,16)
            if space not in ('P','X','Y'):fail(f'Unsupported LOD space: {space}')
        elif line.startswith('_BLOCKDATA '):
            _,s,a,n,v=line.split();space=None
            if s not in ('P','X','Y'):fail(f'Unsupported block space: {s}')
            for offset in range(int(n,16)):
                key=(s,int(a,16)+offset)
                if key in result:fail(f'Duplicate LOD location: {path} {key}')
                result[key]=int(v,16)
        elif line.startswith('_'):
            space=None
        elif space:
            for word in line.split():
                key=(space,address)
                if key in result:fail(f'Duplicate LOD location: {path} {key}')
                result[key]=int(word,16);address+=1
    return result

def regions(words):
    rows=[]
    for (space,address),word in sorted(words.items()):
        if rows and rows[-1]['space']==space and rows[-1]['destination']+len(rows[-1]['words'])==address:
            rows[-1]['words'].append(word)
        else:rows.append({'space':space,'destination':address,'words':[word]})
    return rows

def validate_word(space,address,word):
    if space not in ('P','X','Y') or not isinstance(address,int) or not isinstance(word,int):
        fail(f'Invalid initial-data entry: {(space,address,word)}')
    if not 0<=word<=0xffffff:fail(f'Word outside 24 bits: {word}')
    limit=0x2000 if space=='X' else 0x1c00
    if not (0<=address<limit or 0x400000<=address<0x440000):
        fail(f'Unvalidated RAM/ROM/hole destination: {space}:{address:06x}')

def run(log,command):
    result=subprocess.run([str(x) for x in command],cwd=OUT,env=env,
                          stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=120)
    (OUT/log).write_bytes(result.stdout)
    print(f'{log}: exit {result.returncode}',flush=True)
    if result.returncode:
        print(result.stdout.decode(errors='replace'));raise SystemExit(result.returncode)
    if b'WARNING' in result.stdout and 'assemble' in log:
        print(result.stdout.decode(errors='replace'));fail('Assembler warnings remain')
    return result.stdout

if not args.initial_data.exists():
    fail('Missing initial-data.json: provide the physical [space,address,word] list; no defaults were invented.')
manifest_bytes=args.manifest.read_bytes();manifest=json.loads(manifest_bytes)
initial_bytes=args.initial_data.read_bytes();initial=json.loads(initial_bytes)
if not isinstance(initial,list):fail('initial-data.json must be a list of triples')
input_hashes={str(args.manifest.resolve()):digest(manifest_bytes),
              str(args.initial_data.resolve()):digest(initial_bytes)}
images={};image_owners={}
for segment in manifest['segments']:
    path=args.manifest.parent/segment['file'];data=path.read_bytes()
    sha=digest(data);expected=manifest['image_sha256'][segment['file']]
    if sha!=expected:fail(f'Manifest/image hash mismatch: {path}')
    input_hashes[str(path.resolve())]=sha
    for key,word in lod_words(path).items():
        validate_word(*key,word)
        if key in images:fail(f'Overlapping parent images: {key}')
        images[key]=word;image_owners[key]=segment['file']
layout=manifest['physical_layout']
entry=layout['entry']
if entry!=layout['symbols']['Fresident_braids_entry'][1]:fail('Physical C entry mismatch')
for address in (0x300,0x7f3,0x818,0x85f,0x8b1,0x8df,0x994):
    if ('P',address) not in images:fail(f'Required native API absent: P:{address:x}')

# Separate masked bridge: preserve the entire parent save/restore sequence,
# Retain CE and BSS API0994, removing only the C-time interrupt-mask opening.
bridge_path=args.manifest.parent/'bridge_preempt.asm'
bridge_bytes=bridge_path.read_bytes();input_hashes[str(bridge_path.resolve())]=digest(bridge_bytes)
bridge_text=bridge_bytes.decode()
first=re.split(r'^\s*org\s+p:',bridge_text,flags=re.M|re.I)
if len(first)!=3:fail('Expected exactly bridge and BSS org blocks in bridge_preempt.asm')
bridge='        org p:$b00\n'+first[1].split('\n',1)[1]
bridge,count=re.subn(r'^\s*move\s+#>\$80000,sr\s*$',
                    '        ; boot: IRQ mask and CE retained throughout C',bridge,flags=re.M|re.I)
if count!=1:fail(f'Expected one C-time SR80000 instruction, found {count}')
if not re.search(r'jsr\s+>\$'+f'{entry:x}'+r'\b',bridge,re.I):fail('Boot bridge calls unexpected C entry')
(OUT/'bridge_boot.asm').write_text(bridge+'\n        end\n')
run('bridge-assemble.log',[TOOLS/'asm56300.exe','-B','bridge_boot.cld','--','bridge_boot.asm'])
(OUT/'bridge_boot.lod').write_bytes(run('bridge-lod.log',[TOOLS/'cldlod.exe','bridge_boot.cld']))
bridge_words=lod_words(OUT/'bridge_boot.lod')
for key,word in bridge_words.items():
    if key[0]!='P' or not BOOT_BRIDGE<=key[1]<0xc00:fail(f'Boot bridge exceeds P0B00..0BFF: {key}')
    if key in images:fail(f'Boot bridge collides with parent code: {key}')
    images[key]=word;image_owners[key]='bridge_boot.lod'

resident_path=ROOT/'resident-memory/component-01.json'
resident_bytes=resident_path.read_bytes();resident=json.loads(resident_bytes)
input_hashes[str(resident_path.resolve())]=digest(resident_bytes)
resident_rows=[];resident_words={}
if len(resident['records'])!=23:fail('Expected 23 resident blocks')
for row in resident['records']:
    path=resident_path.parent/row['file'];data=path.read_bytes()
    if digest(data)!=row['sha256'] or len(data)!=row['count']*3:fail(f'Resident block mismatch: {path}')
    input_hashes[str(path.resolve())]=digest(data)
    words=[int.from_bytes(data[i:i+3],'little') for i in range(0,len(data),3)]
    if row['space']!='P':fail('Only the original P resident is supported')
    for i,word in enumerate(words):
        key=('P',row['destination']+i)
        if key in resident_words or key in images:fail(f'Resident/runtime overlap: {key}')
        resident_words[key]=word
    resident_rows.append({'space':'P','destination':row['destination'],'words':words})

initial_words={}
for row in initial:
    if not isinstance(row,list) or len(row)!=3:fail(f'Invalid initial-data row: {row}')
    space,address,word=row
    if space in (0,1):space='X' if space==0 else 'Y'
    validate_word(space,address,word)
    key=(space,address)
    if key in initial_words:fail(f'Duplicate initial-data destination: {key}')
    if space=='P' and (key in images or key in resident_words):fail(f'Initial data overwrites executable code: {key}')
    initial_words[key]=word

# Confirm RAM/code alias policy of the production placement without using
# the size of the emulator as a capacity claim.
offsets={}
for space,address in set(images)|set(initial_words)|set(resident_words):
    if address>=0x400000:
        offset=address&0x3ffff
        old=offsets.setdefault(offset,(space,address))
        if old!=(space,address):fail(f'External low18 alias conflict: {old} / {(space,address)}')
for space,address in initial_words:
    if space=='X' and address<0x100:fail(f'Initial data overwrites stock low state: X:{address:x}')

payload=[];copies=[]
def append_rows(rows,phase):
    for row in rows:
        address=PAYLOAD+len(payload)
        stored=word_lz.encode(row['words']) if args.compress else row['words']
        copies.append({'phase':phase,'space':row['space'],'source':address,
                       'destination':row['destination'],'count':len(row['words']),
                       'stored_words':len(stored)})
        payload.extend(stored)
append_rows(resident_rows,'resident')
append_rows(regions(images),'images')
append_rows(regions(initial_words),'initial-data')
if PAYLOAD+len(payload)>BANK_END:
    fail(f'Payload exceeds candidate P:{STUB:06X}..{BANK_END-1:06X} bank envelope')

def copy_calls(phase):
    lines=[]
    for row in copies:
        if row['phase']!=phase:continue
        lines.extend([f'        move #>${row["source"]:x},r0',
                      f'        move #>${row["destination"]:x},r1',
                      f'        move #>${row["count"]:x},n0',
                      f'        jsr >{"unpack" if args.compress else "copy"}_{row["space"].lower()}'])
    return '\n'.join(lines)

def write(space,address,word):
    return f'        move #>${word:x},a\n        nop\n        move a1,{space.lower()}:>${address:x}'

text=(HERE/'loader.asm.in').read_text().replace('@STUB@',f'${STUB:x}')
for name,phase in [('RESIDENT','resident'),('IMAGES','images'),('INITIAL','initial-data')]:
    text=text.replace('@'+name+'@',copy_calls(phase))
reset=[]
for a in [0x500,0x510,0x511,0x512,0x520,0x521,0x522,0x530,0x531,0x532,0x534]:
    reset.append(write('X',a,0))
reset.extend([write('X',0x501,1),write('X',0x513,128),write('X',0x533,8)])
text=text.replace('@COUNTERS@','\n'.join(reset))
if args.compress:
    text=text.replace('        end\n',word_lz.assembly()+'        end\n')
(OUT/'loader.asm').write_text(text)
run('loader-assemble.log',[TOOLS/'asm56300.exe','-B','loader.cld','--','loader.asm'])
(OUT/'loader.lod').write_bytes(run('loader-lod.log',[TOOLS/'cldlod.exe','loader.cld']))
stub_words=lod_words(OUT/'loader.lod')
if any(s!='P' or not STUB<=a<PAYLOAD for s,a in stub_words):
    fail(f'Loader stub exceeds P:{STUB:06X}..{PAYLOAD-1:06X}')

def emit_lod(words,end=STUB):
    result=[]
    for row in regions(words):
        result.append(f'_DATA {row["space"]} {row["destination"]:06X}')
        for i in range(0,len(row['words']),8):result.append(' '.join(f'{n:06X}' for n in row['words'][i:i+8]))
    result.extend(['',f'_END {end:06X}',''])
    return '\n'.join(result)

payload_words={('P',PAYLOAD+i):word for i,word in enumerate(payload)}
(OUT/'payload.lod').write_text(emit_lod(payload_words))
(OUT/'payload.bin').write_bytes(b''.join(word.to_bytes(3,'little') for word in payload))
(OUT/'cold.lod').write_text(emit_lod(stub_words|payload_words))
result={'candidate_only':True,'not_bam_offsets':True,'entry':STUB,'payload_start':PAYLOAD,
        'compression':'word-lz' if args.compress else 'none',
        'bank_end':BANK_END,
        'payload_end':PAYLOAD+len(payload),'payload_words':len(payload),
        'stub_end':max(a for s,a in stub_words)+1,'stub_words':len(stub_words),
        'boot_bridge_start':BOOT_BRIDGE,'boot_bridge_end':max(a for s,a in bridge_words)+1,
        'physical_c_entry':entry,'parent_manifest_sha256':digest(manifest_bytes),
        'initial_data_words':len(initial_words),'runtime_words':len(images),'resident_words':len(resident_words),
        'copies':copies,'input_sha256':input_hashes,
        'output_sha256':{name:digest((OUT/name).read_bytes()) for name in
                         ['loader.asm','loader.lod','bridge_boot.asm','bridge_boot.lod','payload.lod','payload.bin','cold.lod']}}
for path,sha in input_hashes.items():
    if digest(Path(path).read_bytes())!=sha:fail(f'Input changed while building; regenerate: {path}')
(OUT/'manifest.json').write_text(json.dumps(result,indent=2)+'\n')
print(f'PASS offline generation: {len(resident_words)} resident words, {len(images)} runtime words, '
      f'{len(initial_words)} initial words; stub {len(stub_words)} words; payload ends P:{result["payload_end"]:06X}')
