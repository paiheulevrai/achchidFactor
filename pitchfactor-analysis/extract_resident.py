"""Reconstruct P/X/Y load records returned by the original TjDspDriver.

Offline only. Table addresses/counts come from the driver's select method,
not from recognizing instruction-like data in a linear disassembly.
"""
from pathlib import Path
import hashlib
import json

ROOT = Path(__file__).resolve().parent
# component, linked ROM base, table address, record count, selector evidence
TABLES = [
    (1, 0xd10000, 0xd2c494, 23, 'P:d20956..d20959'),
    (3, 0xd80000, 0xd8849f, 23, 'P:d80af6..d80af9'),
]

def extract(raw, base, table, count):
    if len(raw) % 3:
        raise ValueError('Unaligned image')
    words = [int.from_bytes(raw[i:i+3], 'little') for i in range(0, len(raw), 3)]
    start = table - base
    if start < 0 or start + 4*count > len(words):
        raise ValueError('Table outside image')
    result = []
    occupied = set()
    for i in range(count):
        source, space, destination, length = words[start+4*i:start+4*i+4]
        if space not in (ord('P'), ord('X'), ord('Y')):
            raise ValueError(f'Unsupported memory space {space:x}')
        if not 0 < length <= 0x100000 or destination + length > 0x1000000:
            raise ValueError('Invalid destination span')
        offset = source - base
        if offset < 0 or offset + length > len(words):
            raise ValueError('Source outside image')
        for address in range(destination, destination+length):
            key = (space, address)
            if key in occupied:
                raise ValueError('Overlapping destination')
            occupied.add(key)
        result.append((source, chr(space), destination, length,
                       raw[3*offset:3*(offset+length)]))
    return result

def main():
    out = ROOT / 'resident-memory'
    out.mkdir(exist_ok=True)
    for component, base, table, count, evidence in TABLES:
        path = ROOT / f'PitchFactor_5.2.0[6].bam.components/component-{component:02}.bin'
        raw = path.read_bytes()
        entries = extract(raw, base, table, count)
        manifest = {'component': component, 'base': base, 'table': table,
                    'selector_evidence': evidence, 'records': []}
        for source, space, destination, length, data in entries:
            name = f'component-{component:02}-{space}-{destination:06x}'
            (out / (name+'.bin')).write_bytes(data)
            manifest['records'].append(dict(source=source, space=space,
                destination=destination, count=length, file=name+'.bin',
                sha256=hashlib.sha256(data).hexdigest()))
        (out/f'component-{component:02}.json').write_text(json.dumps(manifest,indent=2)+'\n')
        (out/f'component-{component:02}-load.txt').write_text(''.join(
            f'{r["file"]} {r["space"]} {r["destination"]:x}\n' for r in manifest['records']))
        # Structural negative cases: truncated source and a wrong memory-space tag.
        for broken in (raw[:3*(table-base+4*count-1)],
                       raw[:3*(table-base+1)]+b'BAD'+raw[3*(table-base+2):]):
            try:
                extract(broken,base,table,count)
            except ValueError:
                pass
            else:
                raise AssertionError('Invalid load table accepted')
        print(f'component-{component:02}: {len(entries)} records, '
              f'{sum(e[3] for e in entries)} words; structural rejection checks passed')

if __name__ == '__main__':
    main()
