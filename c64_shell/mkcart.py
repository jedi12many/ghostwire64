"""Make the cartridge: a Magic Desk one, since the Ultimate leaves the REU on
beside it. Bank 0 is bootcart.s, then come the program and the REU's contents.

usage: python c64_shell/mkcart.py build/c64
"""
import os
import struct
import subprocess
import sys

BANK, MOST = 0x2000, 64
where = sys.argv[1]


def banks(data):
    data += bytes(-len(data) % BANK)
    return [data[i:i + BANK] for i in range(0, len(data), BANK)]


def read(name):
    with open(os.path.join(where, name), 'rb') as f:
        return f.read()


prg = read('ghostwire.prg')
assert prg[:2] == b'\x01\x08'
prg, reu = banks(prg[2:]), banks(read('ghostwire.reu'))
count = 1 + len(prg) + len(reu)
if count > MOST:
    sys.exit('too much for a 512K cartridge: %d banks of 8K' % count)
if len(prg) * BANK + 0x801 > 0x8000:
    sys.exit('the program would run into the cartridge')

boot = os.path.join(where, 'bootcart')
with open(boot + '.cfg', 'w') as f:
    f.write('MEMORY { ROM: start = $8000, size = $2000, fill = yes; }\n'
            'SEGMENTS { CODE: load = ROM, type = ro; }\n')
subprocess.run(['ca65', '-D', 'PRG_LEN=%d' % len(prg), '-D',
                'REU_LEN=%d' % len(reu), '-o', boot + '.o',
                'c64_shell/bootcart.s'], check=True)
subprocess.run(['ld65', '-C', boot + '.cfg', '-o', boot + '.bin', boot + '.o'],
               check=True)

# Type 19, and the lines that put 8K at $8000: EXROM low and GAME high.
crt = struct.pack('>16sIHHBB6x32s', b'C64 CARTRIDGE   ', 0x40, 0x100, 19, 0, 1,
                  b'GHOSTWIRE // 64')
for n, bank in enumerate([read('bootcart.bin')] + prg + reu):
    crt += struct.pack('>4sIHHHH', b'CHIP', 0x10 + BANK, 0, n, 0x8000, BANK)
    crt += bank
with open(os.path.join(where, 'ghostwire.crt'), 'wb') as f:
    f.write(crt)
print('%s/ghostwire.crt: %d of %d banks' % (where, count, MOST))
