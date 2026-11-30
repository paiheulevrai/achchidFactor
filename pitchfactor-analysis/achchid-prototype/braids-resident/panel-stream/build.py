"""Build the UI/audio integration separately; never overwrite the existing BAM."""
from pathlib import Path
import hashlib,json,os,re,subprocess,sys
from generate_controls import generate

H=Path(__file__).resolve().parent
BASE=H.parent/'placed-stream'
ROOT=H.parents[2]
TOOLS=Path(os.environ['ACHCHID_DSP_SDK'])
env=os.environ.copy()
env['PATH']=str(TOOLS)+';C:/msys64/mingw64/bin;'+env['PATH']

def run(name,command):
    p=subprocess.run([str(x) for x in command],cwd=H,env=env,stdout=subprocess.PIPE,
                     stderr=subprocess.STDOUT,timeout=180)
    (H/(name+'.log')).write_bytes(p.stdout)
    print(name+': exit '+str(p.returncode),flush=True)
    if p.returncode:
        print(p.stdout.decode(errors='replace'));raise SystemExit(p.returncode)
    return p.stdout

def assemble(name,text):
    (H/(name+'.asm')).write_text(text,encoding='ascii')
    log=run(name+'-assemble',[TOOLS/'asm56300.exe','-B',name+'.cld','--',name+'.asm'])
    if b'WARNING' in log:raise SystemExit(log.decode(errors='replace'))
    (H/(name+'.lod')).write_bytes(run(name+'-lod',[TOOLS/'cldlod.exe',name+'.cld']))

def words(path):
    result={};space=None
    for line in path.read_text().splitlines():
        if line.startswith('_DATA '):
            _,space,address=line.split();address=int(address,16)
        elif line.startswith('_BLOCKDATA '):
            _,s,a,n,value=line.split();space=None
            for i in range(int(n,16)):result[s,int(a,16)+i]=int(value,16)
        elif line.startswith('_'):space=None
        elif space:
            for value in line.split():result[space,address]=int(value,16);address+=1
    return result

generate()
for directory in ('native-events','native-pitch'):(H/directory).mkdir(exist_ok=True)
for name in ('events.c','events.h'):
    source=(ROOT/'achchid-target/native-events'/name).read_text()
    # Native state addresses are already audited by the placed build.
    sys.path.insert(0,str(BASE))
    import placement
    source=re.sub(r'0x[0-9a-f]+',lambda m:hex(placement.data(int(m[0],16))),source,flags=re.I)
    (H/'native-events'/name).write_text(source)
(H/'native-events/constants.h').write_bytes((BASE/'native-events/constants.h').read_bytes())
(H/'native-pitch/pitch.h').write_bytes((ROOT/'achchid-target/native-pitch/pitch.h').read_bytes())
run('voice',[sys.executable,BASE/'build_voice.py','--panel-out',H])
layout=json.loads((H/'layout.json').read_text())
old=json.loads((BASE/'layout.json').read_text())
symbols=layout['symbols']
def symbol(name):return symbols['F'+name][1]

# Only named C objects and entry points move; native APIs stay fixed.
replacements={old['entry']:layout['entry']}
for name in ('resident_output','resident_patch','resident_rx','resident_rx_write','resident_rx_read','resident_rx_fault'):
    replacements[old['symbols']['F'+name][1]]=symbol(name)
replacements[old['symbols']['Fresident_output'][1]+1]=symbol('resident_output')+1
def relocate(text):
    return re.sub(r'\$[0-9a-f]+',lambda m:'$'+format(replacements.get(int(m[0][1:],16),int(m[0][1:],16)),'x'),
                  text,flags=re.I)

names=['filter','biquad','rc','control','limiter','polyphase','stream_linked','reset',
       'queue','render','rx_linked','scheduler_linked','bridge_preempt']
for name in names:
    text=relocate((BASE/(name+'.asm')).read_text())
    for before,after in [('org p:$533','org p:$1000'),('jsr >$533','jsr >$1000'),
                         ('org p:$779','org p:$1200'),('jsr >$779','jsr >$1200')]:
        text=text.replace(before,after)
    if name=='bridge_preempt':
        text=text.split('        org p:$994')[0]
        # BSS arrives zero-filled from the loader; no legacy initializer is called.
        text+='        org p:$994\n        rts\n        end\n'
    if name=='scheduler_linked':
        # Keep the fixed entry; move the larger loop into unused internal P.
        text='        org p:$8b1\n        jmp >panel_loop\n        org p:$d00\n'+text.split('        org p:$8b1\n')[1]
        text=text.replace('serial_audio_loop\n','serial_audio_loop\npanel_loop\n',1)
        text=text.replace('        jsr >$8df\n','        jsr >$c00\n        jsr >$8df\n')
    if name=='control':
        # Apply fine tuning only in the 303 family, before phase increment conversion.
        marker='        store_a $322\n'
        if marker not in text:raise SystemExit('Frequency store not found')
        text=text.replace(marker,'''        move y:>$35d,x0
        move x0,b
        tst b
        jne >fine_ready
        mul_q47 $35b
        asl #1,a,a
fine_ready
'''+marker)
        smooth=''
        for target,current in [(0x35e,0x336),(0x35f,0x31d),(0x360,0x31b),
                               (0x361,0x31c),(0x362,0x25c)]:
            smooth+=f'''        move y:>${target:x},a
        move y:>${current:x},b
        sub b,a
        asr #6,a,a
        add b,a
        nop
        move a1,y:>${current:x}
'''
        text=text.replace('control_sample\n','control_sample\n'+smooth,1)
    if name=='render':
        # The oscillator is called per oversample, not once per host frame.
        text=text.replace('        move l:>$108,a\n        neg a\n','''        move y:>$35d,a
        tst a
        jne >braids_input
        move #>$260,r0
        jsr >$e00
        move y:>$266,a
        move y:>$265,a0
        jmp >input_ready
braids_input
        move l:>$108,a
        neg a
input_ready
''')
    assemble(name,text)

def move(value,dest):return f'        move #>${value:x},r0\n        move r0,{dest}\n'
scan='        org p:$c00\n'
scan+='''        move x:>$5c0,a
        add #1,a
        and #1,a
        nop
        move a1,x:>$5c0
        tst a
        jne >panel_io_done
        move #>$ffffff,m0
        move #>$ffffff,m1
        move #>$ffffff,m4
        jsr >$40069b
'''
scan+=f'''        move x:>$532,x0
        move x0,y:>${symbol('resident_audio_output_under'):x}
        move x:>$512,x0
        move x0,y:>${symbol('resident_audio_pcm_under'):x}
        move x:>$4004a3,x0
        move x0,y:>${symbol('resident_panel_received'):x}
        move x:>$4004de,a
        move x:>$5c1,x0
        cmp x0,a
        jge >panel_adc_not_wrapped
        move #1,x0
        move x0,y:>${symbol('resident_panel_adc_ready'):x}
panel_adc_not_wrapped
        move a1,x:>$5c1
        move #>$4004c0,r0
        move #>${symbol('resident_panel_adc'):x},r1
        nop
        do #30,panel_adc_done
        move x:(r0)+,x0
        move x0,y:(r1)+
panel_adc_done
        move y:>${symbol('resident_panel_scan'):x},a
        add #1,a
        nop
        move a1,y:>${symbol('resident_panel_scan'):x}
        move y:>${symbol('resident_panel_dirty'):x},a
        tst a
        jeq >panel_io_done
        move #>${symbol('resident_panel_words'):x},r0
        move #>$400483,r1
        move #>$400493,r4
        nop
        do #16,panel_words_done
        move y:(r0)+,x0
        move x0,x:(r1)+
        move x0,x:(r4)+
panel_words_done
        clr a
        nop
        move a1,y:>${symbol('resident_panel_dirty'):x}
panel_io_done
        rts
        end
'''
assemble('panel_io',scan);names+=['panel_io']
oscillator=(ROOT/'achchid-prototype/resident_oscillator.asm').read_text().replace('org p:$6400','org p:$e00')
assemble('oscillator',oscillator);names+=['oscillator']
tables=(ROOT/'achchid-target/open303-tables-q21.bin').read_bytes()
if len(tables)!=49176*3:raise SystemExit('Unexpected 303 table size')
wavewords=[int.from_bytes(tables[i:i+3],'little') for i in range(0,len(tables),3)]
text='_DATA Y 428000\n'
text+='\n'.join(' '.join(f'{word:06X}' for word in wavewords[i:i+8])
                for i in range(0,len(wavewords),8))+'\n_END 000000\n'
(H/'waveforms.lod').write_text(text,encoding='ascii');names+=['waveforms']

image={};segments=[]
for name in ['voice',*names]:
    path=H/(name+'.lod')
    for key,value in words(path).items():
        if key in image:raise SystemExit('Image collision: '+str(key))
        image[key]=value
    segments.append({'file':path.name})
if layout['y_end']>=0x41a000:raise SystemExit('C data collides with metadata')
if layout['p_end']>=0x418000:raise SystemExit('C program aliases data')
if any(s=='P' and a<0x400000 and not 0x300<=a<0x1800 for s,a in image):
    raise SystemExit('Internal program outside allocated range')
offsets={}
for space,address in image:
    if address>=0x400000:
        offset=address&0x3ffff
        if offset in offsets:raise SystemExit('External alias '+str((space,address,offsets[offset])))
        offsets[offset]=(space,address)
initial=json.loads((BASE/'initial-data.json').read_text())
# Old C objects/guards must not overwrite the relinked voice.
initial=[row for row in initial if row[1]<0x418000 or row[1]>=0x41a000]
updates={('X',0x5c0):0,('X',0x5c1):0,('Y',0x35b):0,('Y',0x35c):0x400000,('Y',0x35d):1}
defaults={(s,a):w for s,a,w in initial}
for target,current in [(0x35e,0x336),(0x35f,0x31d),(0x360,0x31b),(0x361,0x31c),(0x362,0x25c)]:
    updates['Y',target]=defaults['Y',current]
initial=[row for row in initial if (row[0],row[1]) not in updates]
initial.extend([s,a,w] for (s,a),w in updates.items())
initial.extend(['Y',layout['y_end']+i,0xabcdef] for i in range(8))
for name,count in [('resident_request',4),('resident_sync',24)]:
    start=old['symbols']['F'+name][1]
    original={a:w for s,a,w in json.loads((BASE/'initial-data.json').read_text()) if s=='Y'}
    initial.extend(['Y',symbol(name)+i,original[start+i]] for i in range(count))
seen=set()
for space,address,value in initial:
    key=(space,address)
    if key in seen:raise SystemExit('Duplicate initial data '+str(key))
    seen.add(key)
    if not (address<(0x2000 if space=='X' else 0x1c00) or 0x400000<=address<0x440000):
        raise SystemExit('Initial data outside RAM '+str(key))
    if address>=0x400000:
        offset=address&0x3ffff
        if offset in offsets and offsets[offset]!=key:
            raise SystemExit('Initial data aliases image '+str((key,offsets[offset])))
        offsets[offset]=key
(H/'initial-data.json').write_text(json.dumps(initial)+'\n')
manifest={'segments':segments,'physical_layout':layout,
          'image_sha256':{r['file']:hashlib.sha256((H/r['file']).read_bytes()).hexdigest() for r in segments}}
(H/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
print(f'PASS UI variant: C code end {layout["p_end"]:x}, data end {layout["y_end"]:x}; no overlaps.')
run('loader',[sys.executable,BASE/'loader/build.py','--manifest',H/'manifest.json',
              '--initial-data',H/'initial-data.json','--out',H/'loader'])
