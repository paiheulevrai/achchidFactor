"""Inspect and optionally extract the verified PitchFactor BAM container layout.

Only standard Python libraries are needed. No device communication is performed.
The interpretation is validated on official 3.5.0[4] and 5.2.0[6] containers.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import zlib


def parse(data):
    if not data:
        raise ValueError('Empty BAM')
    description_size = data[0]
    header_offset = 1 + description_size
    if header_offset + 6 > len(data):
        raise ValueError('Truncated description/header')
    header_size, count, flags = struct.unpack_from('>HHH', data, header_offset)
    if not 1 <= count <= 8 or header_size < 6 + 8 * count:
        raise ValueError('Invalid component directory')
    end = header_offset + header_size
    payload_offset = end + 4 * (count + 1)
    if payload_offset > len(data):
        raise ValueError('Truncated size table')
    sizes = struct.unpack_from('>' + 'I' * (count + 1), data, end)
    if sizes[0] != sum(sizes[1:]) or payload_offset + sizes[0] != len(data):
        raise ValueError('Inconsistent compressed sizes')
    directory = []
    cursor = payload_offset
    for index in range(count):
        size_and_flags, destination = struct.unpack_from('>II', data, header_offset + 6 + 8 * index)
        expected = size_and_flags & 0xffffff
        compressed_size = sizes[index + 1]
        compressed = data[cursor:cursor + compressed_size]
        decoder = zlib.decompressobj()
        try:
            decoded = decoder.decompress(compressed, expected + 1)
        except zlib.error as error:
            raise ValueError(f'Component {index}: invalid zlib stream') from error
        if len(decoded) != expected or not decoder.eof or decoder.unused_data or decoder.unconsumed_tail:
            raise ValueError(f'Component {index}: length/stream boundary mismatch')
        entry = {
            'index': index,
            'offset': cursor,
            'compressed_bytes': compressed_size,
            'decoded_bytes': expected,
            'flags': size_and_flags >> 24,
            'destination': destination,
            'decoded_sha256': hashlib.sha256(decoded).hexdigest(),
        }
        directory.append((entry, compressed, decoded))
        cursor += compressed_size
    # Reconstruct every field and preserve original compression bytes. This is
    # an unmodified container round trip, not an image modification/flash tool.
    description = data[1:header_offset]
    inner_description = data[header_offset + 6 + count * 8:end]
    rebuilt = bytes([description_size]) + description + struct.pack('>HHH', header_size, count, flags)
    for entry, _, _ in directory:
        rebuilt += struct.pack('>II', entry['flags'] << 24 | entry['decoded_bytes'], entry['destination'])
    rebuilt += inner_description + struct.pack('>' + 'I' * len(sizes), *sizes)
    rebuilt += b''.join(compressed for _, compressed, _ in directory)
    if rebuilt != data:
        raise ValueError('Unmodified round trip differs')
    manifest = {
        'description': description.rstrip(b'\0').decode('ascii'),
        'header_offset': header_offset,
        'header_size': header_size,
        'header_flags': flags,
        'payload_offset': payload_offset,
        'md5': hashlib.md5(data).hexdigest(),
        'sha256': hashlib.sha256(data).hexdigest(),
        'components': [entry for entry, _, _ in directory],
        'unmodified_roundtrip': 'byte-identical',
    }
    return manifest, [decoded for _, _, decoded in directory]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('firmware', type=Path)
    parser.add_argument('--out', type=Path)
    parser.add_argument('--self-test', action='store_true')
    args = parser.parse_args()
    data = args.firmware.read_bytes()
    manifest, components = parse(data)
    if args.self_test:
        altered = bytearray(data)
        altered[-1] ^= 1
        for invalid in (data[:-1], bytes(altered)):
            try:
                parse(invalid)
            except ValueError:
                continue
            raise AssertionError('Invalid/truncated container was accepted')
        print('PASS: sizes, every zlib checksum, decoded lengths, byte-identical round trip, corruption/truncation rejection')
    if args.out:
        args.out.mkdir(parents=True, exist_ok=True)
        for index, decoded in enumerate(components):
            (args.out / f'component-{index:02d}.bin').write_bytes(decoded)
        (args.out / 'bam-manifest.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(manifest, indent=2))


if __name__ == '__main__':
    main()
