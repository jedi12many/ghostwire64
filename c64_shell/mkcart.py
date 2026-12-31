"""Make the cartridge: a Magic Desk one, since the Ultimate leaves the REU on
beside it. Bank 0 is bootcart.s, then come the program and the REU's contents,
packed, as they are more than the 512K that such a cartridge has.

usage: python c64_shell/mkcart.py build/c64
"""
import multiprocessing
import os
import struct
import subprocess
import sys

BANK, MOST = 0x2000, 64
TRIES = 48                               # places to look for a match in


def banks(data):
    data += bytes(-len(data) % BANK)
    return [data[i:i + BANK] for i in range(0, len(data), BANK)]


def pack(data):
    """One bank of it, for bootcart.s to unpack:
        0           the end
        1..127      so many bytes follow
        128..191    2..65 bytes again from 1..256 back: one byte, less 1
        192..255    3..66 bytes again from further back: two bytes"""
    size, seen = len(data), {}
    near, far = [(0, 0)] * size, [(0, 0)] * size
    for i in range(size - 1):
        key = data[i:i + 2]
        places = seen.setdefault(key, [])
        most = min(66, size - i)
        for at in places[:-TRIES - 1:-1]:
            best = near if i - at <= 256 else far
            had = best[i][0]
            if had and (had >= most or data[at + had] != data[i + had]):
                continue
            n = 2
            while n < most and data[at + n] == data[i + n]:
                n += 1
            if n > had:
                best[i] = (n, i - at)
        places.append(i)
    cost, how = [0] * (size + 1), [None] * size
    for i in range(size - 1, -1, -1):
        cost[i] = cost[i + 1] + 1
        n, back = near[i]
        n = min(n, 65)
        if n >= 2 and cost[i + n] + 2 < cost[i]:
            cost[i], how[i] = cost[i + n] + 2, (n, back)
        n, back = far[i]
        if n >= 3 and cost[i + n] + 3 < cost[i]:
            cost[i], how[i] = cost[i + n] + 3, (n, back)
    out, plain, i = bytearray(), bytearray(), 0
    while i <= size:
        if plain and (i == size or how[i] or len(plain) == 127):
            out += bytes([len(plain)]) + plain
            plain = bytearray()
        if i == size:
            break
        if not how[i]:
            plain.append(data[i])
            i += 1
            continue
        n, back = how[i]
        if back <= 256:
            out += bytes([128 + n - 2, back - 1])
        else:
            out += bytes([192 + n - 3, back & 255, back >> 8])
        i += n
    out.append(0)
    assert unpack(out) == data
    return bytes(out)


def unpack(packed):
    out, at = bytearray(), 0
    while packed[at]:
        t = packed[at]
        if t < 128:
            out += packed[at + 1:at + 1 + t]
            at += 1 + t
            continue
        if t < 192:
            n, back = t - 126, packed[at + 1] + 1
            at += 2
        else:
            n, back = t - 189, packed[at + 1] + 256 * packed[at + 2]
            at += 3
        for _ in range(n):
            out.append(out[-back])
    return out


def main(where):
    def read(name):
        with open(os.path.join(where, name), 'rb') as f:
            return f.read()

    prg = read('ghostwire.prg')
    assert prg[:2] == b'\x01\x08'
    prg, reu = banks(prg[2:]), banks(read('ghostwire.reu'))
    if len(prg) * BANK + 0x801 > 0x8000:
        sys.exit('the program would run into the cartridge')
    with multiprocessing.Pool(min(8, os.cpu_count() or 1)) as pool:
        packed = banks(b''.join(pool.map(pack, reu)))
    count = 1 + len(prg) + len(packed)
    if count > MOST:
        sys.exit('too much for a 512K cartridge: %d banks of 8K' % count)

    boot = os.path.join(where, 'bootcart')
    with open(boot + '.cfg', 'w') as f:
        f.write('MEMORY { ROM: start = $8000, size = $2000, fill = yes; }\n'
                'SEGMENTS { CODE: load = ROM, type = ro; }\n')
    subprocess.run(['ca65', '-D', 'PRG_LEN=%d' % len(prg), '-D',
                    'REU_LEN=%d' % len(reu), '-o', boot + '.o',
                    'c64_shell/bootcart.s'], check=True)
    subprocess.run(['ld65', '-C', boot + '.cfg', '-o', boot + '.bin',
                    boot + '.o'], check=True)

    # Type 19, and the lines that put 8K at $8000: EXROM low and GAME high.
    crt = struct.pack('>16sIHHBB6x32s', b'C64 CARTRIDGE   ', 0x40, 0x100, 19,
                      0, 1, b'GHOSTWIRE // 64')
    for n, bank in enumerate([read('bootcart.bin')] + prg + packed):
        crt += struct.pack('>4sIHHHH', b'CHIP', 0x10 + BANK, 0, n, 0x8000,
                           BANK)
        crt += bank
    with open(os.path.join(where, 'ghostwire.crt'), 'wb') as f:
        f.write(crt)
    print('%s/ghostwire.crt: %d of %d banks' % (where, count, MOST))


if __name__ == '__main__':
    main(sys.argv[1])
