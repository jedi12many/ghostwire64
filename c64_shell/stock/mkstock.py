"""Builds ghoststock.crt, the Sys-Op fight and Backdoor Dash for a C64 with
nothing added: no REU and no turbo. It is a trial of how the whole game could
run on one.

usage, from the top folder: python c64_shell/stock/mkstock.py build/c64

A Magic Desk cartridge, 8K to a bank:
    bank 0       boot.s
    from bank 1  the fight's program, and then the dash's: boot.s copies one of
                 them to $0801, and each can start the other
    after them   art, by pages of 256 bytes: for each of duel.bin's figures (see
                 ../duel_art.py), facing right and then left, one page of where
                 its sprites go and one for each pose; the flashes; the places;
                 the pictures made here; and the dash's sprites (dashart.py)

Made here are the pictures of all that flies about in a fight. A 1 MHz machine
has no time to work them out, so there is one for each of the eight places a
thing can be within a cell. A picture is a list of cells:
    count, and 128 if it covers what is behind it
    then for each cell: columns right, rows down, colour (0: as asked), 8 bytes
"""
import os
import re
import struct
import subprocess
import sys

sys.dont_write_bytecode = True
import dashart  # noqa: E402

BANK = 0x2000
HERE = "c64_shell/stock"
OUT = sys.argv[1]
WORK = OUT + "/stock"
BOTH = ["bit_jumper/core/sid_audio.c", HERE + "/shared.c"]
FIGHT = ["core/duel.c", HERE + "/main.c", HERE + "/fight.c"] + BOTH
DASH = ["bit_jumper/core/bit_jumper_core.c", HERE + "/dash.c"] + BOTH
CYAN, LRED, LBLUE, WHITE = 3, 10, 14, 1
WHITE_, YELLOW, ORANGE, RED = 1, 7, 8, 2
FIGURES, POSES = 6, 26
PLACE_Y, FLOOR = 24, 122                  # of the pane: as in ../duel64.c


class Pic:
    """Dots, by where they are from the thing's own cell."""
    def __init__(self, solid=False):
        self.cells, self.solid = {}, solid

    def box(self, x, y, w, h, color=0, on=1):
        for j in range(y, y + h):
            for i in range(x, x + w):
                c = self.cells.setdefault((j >> 3, i >> 3), [0, bytearray(8)])
                if on:
                    c[0] = color
                    c[1][j & 7] |= 0x80 >> (i & 7)
                else:
                    c[1][j & 7] &= ~(0x80 >> (i & 7)) & 255

    def data(self):
        out = bytearray([len(self.cells) | (128 if self.solid else 0)])
        for (row, col), (color, bits) in sorted(self.cells.items()):
            out += bytes([col & 255, row & 255, color << 4]) + bits
        assert len(out) < 256, len(out)
        return bytes(out)


def things():
    """Every picture, by name: a list for each, of steps times eight."""
    pics = {}

    def add(name, make):
        pics.setdefault(name, []).extend(make(s) for s in range(8))

    def y(pane):
        return pane - PLACE_Y

    for way, d in (("R", 1), ("L", -1)):
        def pulse(s, d=d):
            p, top = Pic(), y(FLOOR - 33)
            p.box(s - (14 if d > 0 else -4), top + 2, 11, 2, LBLUE)
            p.box(s - 4, top, 9, 6, CYAN)
            return p

        def pierce(s, d=d):
            p = Pic()
            p.box(s - 30 if d > 0 else s, y(FLOOR - 32), 31, 4, WHITE)
            return p
        add("PULSE_" + way, pulse)
        add("PIERCE_" + way, pierce)
        for step in range(3):
            def arc(s, d=d, step=step):
                p, h = Pic(), 36
                for i in range(0, h, 2):
                    bend = int((i - h // 2) ** 2 / 34)
                    p.box(s - d * bend - 2, y(FLOOR - 38) + i, 5, 2,
                          CYAN if (i // 2 + step) % 3 else WHITE)
                return p
            add("ARC_" + way, arc)

        def trail(s, d=d):
            p = Pic()
            for n in range(4):
                p.box(s + (-48 - n * 5 if d > 0 else 16 + n * 5),
                      y(FLOOR) - 12 - n * 5, 32 - n * 4, 2)
            return p
        add("TRAIL_" + way, trail)

    def wall(s):
        p = Pic()
        for i in range(0, 27, 6):
            p.box(s - 6, y(FLOOR - 27) + i, 5 if i & 2 else 8, 5)
            p.box(s + (0 if i & 2 else 3), y(FLOOR - 27) + i,
                  7 if i & 2 else 4, 5)
        return p
    add("WALL", wall)
    for step in range(4):
        def ice(s, step=step):
            p, top = Pic(), y(FLOOR - 38)
            p.box(s - 5, top + 1, 11, 7, CYAN)
            p.box(s - 3, top - 1, 7, 11, CYAN)
            p.box(s - 1, top + 3, 3, 3, 0, 0)
            p.box(s - 9 - step, top - 1 + (step & 1), 5 + step, 1, CYAN)
            p.box(s + 5, top - 1 + (step & 1), 5 + step, 1, CYAN)
            return p
        add("ICE", ice)

    def warn(s):
        p = Pic()
        p.box(s - 15, y(FLOOR), 30, 4)
        for i in range(4):
            p.box(s - 1 - i, y(FLOOR) - 9 + i, 2 * i + 2, 1)
        return p
    add("WARN", warn)
    for step in range(3):
        def pit(s, step=step):
            p = Pic(True)
            top = y(FLOOR - 2)
            p.box(s - 17, top, 34, 15, 0, 0)
            p.box(s - 17, top, 2, 15, LRED)
            p.box(s + 15, top, 2, 15, LRED)
            for i in range(5):
                p.box(s - 13 + i * 6, top + 11 - (step * 3 + i * 5) % 9, 2, 3,
                      LRED)
            return p
        add("PIT", pit)

    # Sparks are set down on every fourth pixel: step, then down, then across.
    ray = [(4, 0), (3, 3), (0, 4), (-3, 3), (-4, 0), (-3, -3), (0, -4), (3, -3)]
    pics["SPARK"] = []
    for step, ink in enumerate((WHITE, YELLOW, YELLOW, ORANGE)):
        reach = 5 + step * 2
        for down in (0, 4):
            for across in (0, 4):
                p = Pic()
                for rx, ry in ray:
                    p.box(across + int(rx * reach / 2),
                          down + int(ry * reach / 2), 3, 2, ink)
                pics["SPARK"].append(p)
    return pics


def mirror(page):
    """Four multicolour sprites, facing the other way."""
    def turn(b):
        return b >> 6 | b >> 2 & 0x0C | b << 2 & 0x30 | b << 6 & 0xC0
    out = bytearray(256)
    for s in range(0, 256, 64):
        for r in range(0, 63, 3):
            for i in range(3):
                out[s + r + i] = turn(page[s + r + 2 - i])
    return bytes(out)


def figures(duel):
    """Both ways round. After a pose's four x and y (8 bytes to a pose) there is
    a byte for each, how far left of the feet it goes."""
    out = bytearray()
    for f in range(FIGURES):
        page = duel[f * (POSES + 1) * 256:][:(POSES + 1) * 256]
        for left in (0, 1):
            where = bytearray(page[:POSES * 8])
            least = bytearray()
            for p in range(POSES):
                at = []
                for i in range(p * 8, p * 8 + 8, 2):
                    if left:
                        where[i] = (-24 - where[i]) & 255
                    if where[i + 1]:
                        at.append((where[i] + 128 & 255) - 128)
                least.append(min(at) & 255)
            out += (where + least).ljust(256, b"\0")
            for p in range(POSES):
                pose = page[(p + 1) * 256:][:256]
                out += mirror(pose) if left else pose
    return bytes(out) + duel[FIGURES * (POSES + 1) * 256:]


def font():
    text = open("bit_jumper/pc_shell/gfx.c").read()
    rows = re.findall(r"\{ ((?:0x\w\w,){7}0x\w\w) \}", text)[:64]
    assert len(rows) == 64
    return [bytes(int(v, 16) for v in r.split(",")) for r in rows]


def word(glyphs, text, inks):
    """Letters three times as large, solid, in the middle of the place."""
    out, left = [], (26 - 3 * len(text)) // 2
    for row in range(3):
        p = Pic(True)
        for i, ch in enumerate(text):
            for line in range(8):
                big = glyphs[ord(ch) - 32][(row * 8 + line) // 3]
                for bit in range(24):
                    x = (left + 3 * i) * 8 + bit
                    p.box(x, line, 1, 1, inks[row], big >> (7 - bit // 3) & 1)
        for c in p.cells.values():
            c[0] = inks[row]
        out.append(p)
    return out


def run(*a):
    subprocess.run(a, check=True)


def program(name, sources, config, flags, made, defines):
    """One that boot.s can start, as whole banks. Its labels are left in
    name.lbl."""
    work = WORK + "/" + name
    os.makedirs(work, exist_ok=True)
    with open(work + "/made.s", "w") as f:
        f.write(made)
    with open(work + "/made.h", "w") as f:
        f.write("/* By mkstock.py. */\n")
        for d in defines:
            f.write("#define %s %u\n" % d)
    objects = []
    for path in sources:
        o = "%s/%s" % (work, os.path.basename(path)[:-2])
        run("cc65", "-t", "none", "-Or", "-Cl", "-DGW_C64", "-DGW_STOCK",
            *flags, "-I", "core", "-I", "bit_jumper/core", "-I", HERE,
            "-I", work, "-I", "bit_jumper/pc_shell", "-o", o + ".s", path)
        if os.environ.get("NAMES"):           # for a profile: private ones too
            text = open(o + ".s").read()
            text = re.sub(r"\n\.proc\t(\w+): near", r"\n\t.export \1\g<0>",
                          text)
            open(o + ".s", "w").write(text)
        run("ca65", "-g", "-o", o + ".o", o + ".s")
        objects.append(o + ".o")
    run("ca65", *(["-D", "DASH"] if name == "dash" else []), "-I", HERE,
        "-o", work + "/low.o", HERE + "/low.s")
    run("ca65", "-o", work + "/made.o", work + "/made.s")
    run("ld65", "-C", HERE + "/" + config, "-m", work + ".map",
        "-Ln", work + ".lbl", "-o", work + ".bin",
        *objects, work + "/low.o", work + "/made.o", "none.lib")
    p = open(work + ".bin", "rb").read()
    return p + bytes(-len(p) % BANK)


def main():
    os.makedirs(WORK, exist_ok=True)
    pics, glyphs = things(), font()
    gold, ice, blood = (1, 7, 8), (1, 3, 14), (1, 10, 2)
    words = [("ROUND 1", ice), ("ROUND 2", ice), ("ROUND 3", ice),
             ("FIGHT!", gold), ("K.O.", gold), ("K.O.", blood),
             ("TIME", gold), ("TIME", blood)]
    # A word is more than one picture may hold, so it is a row at a time.
    rows = []
    for text, inks in words:
        for p in word(glyphs, text, inks):
            for half in (0, 1):
                q = Pic(True)
                q.cells = {k: c for k, c in p.cells.items()
                           if (k[1] >= 13) == bool(half)}
                rows.append(q)
    pics["WORD"] = rows

    # No picture lies across two banks.
    art, table, names = bytearray(), [], {}
    for name, some in pics.items():
        names[name] = len(table)
        for p in some:
            d = p.data()
            if len(art) % BANK + len(d) > BANK:
                art += bytes(-len(art) % BANK)
            table.append(len(art))
            art += d
    assert len(table) <= 256, len(table)

    duel = figures(open(OUT + "/duel.bin", "rb").read())
    duel += bytes(-len(duel) % BANK)

    def bytes_of(name, v):
        lines = ["\t.export %s\n%s:\n" % (name, name)]
        for i in range(0, len(v), 16):
            lines.append("\t.byte %s\n" % ",".join(map(str, v[i:i + 16])))
        return "".join(lines)
    letters = '\t.segment "RODATA"\n' + \
        bytes_of("_font", b"".join(glyphs))

    def fight(first):
        """The program, for art that starts in this bank."""
        at = [first * BANK + len(duel) + t for t in table]
        made = '\t.segment "LOWDATA"\n' + \
            bytes_of("im_bank", [a // BANK for a in at]) + \
            bytes_of("im_hi", [0x80 + (a % BANK >> 8) for a in at]) + \
            bytes_of("im_lo", [a & 255 for a in at])
        names_ = [("ART_PAGE", first * BANK // 256)]
        names_ += [("IM_" + name, n) for name, n in names.items()]
        return program("fight", FIGHT, "stock.cfg", [], made + letters, names_)

    def dash(first):
        page = (first * BANK + len(duel) + len(art)) // 256
        return program("dash", DASH, "dash.cfg", ["-DGW_DASH"],
                       dashart.tables() + letters, [("SPRITE_PAGE", page)])
    art += bytes(-len(art) % 256)
    first = 0
    while True:                               # until they are as long as thought
        one, two = fight(first), dash(first)
        was, first = first, 1 + (len(one) + len(two)) // BANK
        if was == first:
            break
    run("ca65", "-D", "FIGHT_BANKS=%d" % (len(one) // BANK),
        "-D", "DASH_BANKS=%d" % (len(two) // BANK), "-o",
        WORK + "/boot.o", HERE + "/boot.s")
    run("ld65", "-C", HERE + "/boot.cfg", "-o", WORK + "/boot.bin",
        WORK + "/boot.o")
    rom = open(WORK + "/boot.bin", "rb").read() + one + two + duel + art
    rom += dashart.sprites()
    rom += bytes(-len(rom) % BANK)
    crt = struct.pack(">16sIHHBB6x32s", b"C64 CARTRIDGE   ", 0x40, 0x100, 19,
                      0, 1, b"GHOSTWIRE STOCK TEST")
    for n in range(len(rom) // BANK):
        crt += struct.pack(">4sIHHHH", b"CHIP", 0x10 + BANK, 0, n, 0x8000,
                           BANK) + rom[n * BANK:(n + 1) * BANK]
    with open(OUT + "/ghoststock.crt", "wb") as f:
        f.write(crt)
    print("%s/ghoststock.crt: %d banks, %d of them the fight and %d the dash;"
          " %d pictures in %dK" %
          (OUT, len(rom) // BANK, len(one) // BANK, len(two) // BANK,
           len(table), len(art) // 1024 + 1))


if __name__ == "__main__":
    main()
