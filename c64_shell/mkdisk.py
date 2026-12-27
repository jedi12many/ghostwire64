"""Make the D81: the program first, so LOAD"*",8,1 finds it, then its pages.

usage: python c64_shell/mkdisk.py c1541 build/c64
"""
import os
import subprocess
import sys

tool, where = sys.argv[1:3]
image = os.path.join(where, 'ghostwire.d81')
files = [('ghostwire.prg', 'ghostwire')]
count = os.path.getsize(os.path.join(where, 'ghostwire.reu')) // 0x4000
files += [('gw%02d' % i,) * 2 for i in range(count)]
args = [tool, '-format', 'ghostwire,64', 'd81', image]
for name, on_disk in files:
    args += ['-write', os.path.join(where, name), on_disk]
run = subprocess.run(args, capture_output=True, text=True)
if run.returncode:
    sys.exit(run.stdout + run.stderr)
print('%s: the program and %d page files' % (image, count))
