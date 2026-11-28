"""Lossless 24-bit packets: literal runs or length/distance backreferences."""
from collections import defaultdict


def decode(packets, count):
    output = []
    cursor = 0
    while len(output) < count:
        if cursor >= len(packets):
            raise ValueError('Truncated LZ header')
        header = packets[cursor]
        cursor += 1
        if not 0 <= header <= 0xffffff:
            raise ValueError('LZ word outside 24 bits')
        if header & 0x800000:
            length = ((header >> 16) & 127) + 3
            distance = (header & 65535) + 1
            if distance > len(output) or len(output) + length > count:
                raise ValueError('Invalid LZ backreference')
            for _ in range(length):
                output.append(output[-distance])
        else:
            length = header
            if not length or cursor + length > len(packets) or len(output) + length > count:
                raise ValueError('Invalid LZ literal run')
            literals = packets[cursor:cursor + length]
            if any(not 0 <= value <= 0xffffff for value in literals):
                raise ValueError('LZ literal outside 24 bits')
            output.extend(literals)
            cursor += length
    if cursor != len(packets):
        raise ValueError('Trailing LZ data')
    return output


def encode(words):
    seen = defaultdict(list)
    packets, literals = [], []
    index = 0
    while index < len(words):
        key = tuple(words[index:index + 3])
        length, distance = 0, 0
        for previous in reversed(seen[key][-32:]):
            if index - previous > 65536:
                continue
            match = 3
            while match < 130 and index + match < len(words) and words[previous + match] == words[index + match]:
                match += 1
            if match > length:
                length, distance = match, index - previous
        if length >= 3:
            if literals:
                packets.extend([len(literals), *literals])
                literals = []
            packets.append(0x800000 | ((length - 3) << 16) | (distance - 1))
            step = length
        else:
            literals.append(words[index])
            step = 1
        for position in range(index, index + step):
            seen[tuple(words[position:position + 3])].append(position)
        index += step
    if literals:
        packets.extend([len(literals), *literals])
    if decode(packets, len(words)) != words:
        raise ValueError('LZ roundtrip mismatch')
    return packets


def assembly():
    text = ''
    for space in ('p', 'x', 'y'):
        text += f'''
unpack_{space}
        move p:(r0)+,a
        tst a
        jlt >backref_{space}
        move a1,x0
        nop
        do x0,literal_done_{space}
        move p:(r0)+,x1
        move x1,{space}:(r1)+
literal_done_{space}
        jmp >packet_done_{space}
backref_{space}
        move a1,x1
        and #>$ffff,a
        add #1,a
        move r1,b
        sub a,b
        nop
        move b1,r2
        move x1,a
        asr #16,a,a
        and #127,a
        add #3,a
        nop
        move a1,x0
        nop
        do x0,backref_done_{space}
        move {space}:(r2)+,x1
        move x1,{space}:(r1)+
backref_done_{space}
packet_done_{space}
        move n0,a
        sub x0,a
        nop
        move a1,n0
        tst a
        jne >unpack_{space}
        rts
'''
    return text


if __name__ == '__main__':
    import random
    rng = random.Random(56367)
    cases = [[], [0], [0xffffff], [0] * 1000, list(range(1000)),
             [rng.randrange(1 << 24) for _ in range(1000)],
             [0x800000, 0xffffff, 3] * 1000]
    for words in cases:
        assert decode(encode(words), len(words)) == words
    for packets, count in [([], 1), ([0], 1), ([0x800000], 3),
                           ([1], 1), ([1, 0, 1], 1), ([1, 1 << 24], 1),
                           ([1, 0, 0x800000], 2)]:
        try:
            decode(packets, count)
        except ValueError:
            pass
        else:
            raise AssertionError('Malformed LZ accepted')
    print('PASS word LZ roundtrips and malformed packets')
