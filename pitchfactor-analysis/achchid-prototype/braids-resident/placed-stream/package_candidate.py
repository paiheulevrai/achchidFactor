"""Build an offline BAM candidate, preserving all other official components."""
from pathlib import Path
import argparse,hashlib,json,struct,zlib,sys
H=Path(__file__).resolve().parent;R=H.parents[2]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--stage',type=Path,default=H/'loader/app-window')
parser.add_argument('--out',type=Path,default=H/'candidate')
args=parser.parse_args()
sys.path.insert(0,str(R))
from inspect_bam import parse
original=R/'PitchFactor_5.2.0[6].bam'
data=original.read_bytes();meta,components=parse(data)
assert meta['sha256']=='9fab4fa00238de1f143dfc519645f45f5062aebb759c430682e94353ca367455'
stage=args.stage.resolve();loader=json.loads((stage/'manifest.json').read_text())
assert 0xd2cf75<=loader['entry']<loader['stub_end']<=loader['payload_start']
assert loader['payload_start']<loader['payload_end']<=0xd3fd7b
for path,digest in loader['input_sha256'].items():
    assert hashlib.sha256(Path(path).read_bytes()).hexdigest()==digest,path
for name,digest in loader['output_sha256'].items():
    assert hashlib.sha256((stage/name).read_bytes()).hexdigest()==digest,name
image=bytearray(components[1]);base=0xd10000
assert len(image)==0x30000*3
hook=(0xd25318-base)*3
assert int.from_bytes(image[hook:hook+3],'little')==0xd1a743
image[hook:hook+3]=loader['entry'].to_bytes(3,'little')
space=None;address=0;changed=[]
for line in (stage/'cold.lod').read_text().splitlines():
    if line.startswith('_DATA '):
        _,space,a=line.split();address=int(a,16);assert space=='P'
    elif line.startswith('_'):space=None
    elif space:
        for word in line.split():
            offset=(address-base)*3
            assert 0<=offset<len(image)-2
            assert image[offset:offset+3]==b'\xff'*3,(hex(address),'not erased fill')
            value=int(word,16);image[offset:offset+3]=value.to_bytes(3,'little')
            changed.append(address);address+=1
assert len(changed)==loader['stub_words']+loader['payload_words']
assert len(set(changed))==len(changed)
# Reuse every unchanged compressed stream and every directory/header field.
streams=[]
for i,row in enumerate(meta['components']):
    streams.append(zlib.compress(bytes(image),9) if i==1 else
                   data[row['offset']:row['offset']+row['compressed_bytes']])
size_start=meta['header_offset']+meta['header_size']
result=data[:size_start]+struct.pack('>'+'I'*(len(streams)+1),
                                   sum(map(len,streams)),*map(len,streams))+b''.join(streams)
check,decoded=parse(result)
assert decoded[1]==image
for i in (0,2,3,4):assert decoded[i]==components[i],i
for invalid in (result[:-1],result[:-1]+bytes([result[-1]^1])):
    try:parse(invalid)
    except ValueError:pass
    else:raise AssertionError('Invalid BAM accepted')
allowed={hook,hook+1,hook+2}
for a in changed:allowed.update(range((a-base)*3,(a-base)*3+3))
diff=[i for i,(a,b) in enumerate(zip(components[1],image)) if a!=b]
assert all(i in allowed for i in diff)
out=args.out.resolve();out.mkdir(parents=True,exist_ok=True)
(out/'aChChid-PitchFactor-lab.bam').write_bytes(result)
(out/'component-01.bin').write_bytes(image)
manifest={'offline_candidate_only':True,'original_sha256':meta['sha256'],
          'candidate_sha256':hashlib.sha256(result).hexdigest(),
          'component_01_sha256':hashlib.sha256(image).hexdigest(),
          'loader_manifest_sha256':hashlib.sha256((stage/'manifest.json').read_bytes()).hexdigest(),
          'entry_hook':{'address':0xd25318,'old':0xd1a743,'new':loader['entry']},
          'unchanged_components':[0,2,3,4],'changed_component_bytes':len(diff),
          'inserted_words':len(changed),'stub_words':loader['stub_words'],
          'payload_words':loader['payload_words'],'container':check,
          'compression':loader.get('compression','none'),
          'flash_ranges':[[loader['entry'],loader['stub_end']],
                          [loader['payload_start'],loader['payload_end']]]}
(out/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
print('PASS BAM parse/reconstruction, every zlib checksum, corruption/truncation rejection.',flush=True)
print('PASS components 0/2/3/4 unchanged; component 1 changes only hook and explicitly verified FF ranges.',flush=True)
print('Candidate SHA256 '+manifest['candidate_sha256'],flush=True)
