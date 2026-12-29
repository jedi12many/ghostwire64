"""What mkstock.py puts in the cartridge for Backdoor Dash: its sprites, and the
tables that ../stock/track.s draws with. The figures are those of
bit_jumper/pc_shell/draw_pane.c, read from there."""
import re

W, H = 24, 21                             # a sprite
FIRST = 16                                # it goes to $C400
PANE = "bit_jumper/pc_shell/draw_pane.c"
LRED, LGREEN, ORANGE, YELLOW, WHITE, BLACK, BLUE, LBLUE = \
    10, 13, 8, 7, 1, 0, 6, 14


def strings(name):
    text = open(PANE).read()
    block = text[text.index(name):]
    return re.findall(r'"([^"]*)"', block[:block.index("};")])


def hires(dots):
    out = bytearray(64)
    for x, y in dots:
        if 0 <= x < W and 0 <= y < H:
            out[y * 3 + (x >> 3)] |= 0x80 >> (x & 7)
    return bytes(out)


def multi(dots):
    """dots: { (x, y): 1 black, 2 its own colour or 3 white }, x in pairs."""
    out = bytearray(64)
    for (x, y), v in dots.items():
        if 0 <= x < W // 2 and 0 <= y < H:
            at, by = y * 3 + (x >> 2), 6 - 2 * (x & 3)
            out[at] = out[at] & ~(3 << by) & 255 | v << by
    return bytes(out)


def noise(a, b):
    """hash2() of draw_pane.c."""
    m = 0xFFFFFFFF
    h = (a * 374761393 + b * 668265263) & m
    h = (h ^ h >> 13) * 1274126177 & m
    return h ^ h >> 16


def sprites():
    """In the order of the enum in dash.c, 64 bytes each."""
    top, legs = strings("*runner_top[13]"), strings("*runner_legs[3][8]")
    out, ink = [], {"k": 1, "g": 2, "w": 3}

    def look(rows, y, inks):
        return {(x, y + j): inks[c] for j, line in enumerate(rows)
                for x, c in enumerate(line) if c in inks}
    body = look(top, 0, ink)
    # a boot is white on both, so it is the legs' colour here
    feet = [look(legs[f * 8:f * 8 + 8], 13, {"c": 2, "w": 3})
            for f in range(3)]
    out.append(multi(body))
    out += [multi(f) for f in feet]

    # Hunter-Seeker ICE: its eyes are holes
    ice = strings("*art[BJ_ICE_H]")
    out.append(hires((x, y) for y, line in enumerate(ice)
                     for x, c in enumerate(line) if c in "rR"))
    # the three attack programs, from their own x and 9 above their y
    out.append(hires((x, 9 + y) for x in range(6) for y in (0, 1)))
    out.append(hires((x, 9 + y) for x in range(10) for y in (0, 1)))
    out.append(hires((4 - abs(d) // 2 + i, 9 + d) for d in range(-9, 11)
                     for i in range(3)))
    # the shield, twice as wide
    ring = [(7, -1), (11, -1), (15, -1), (19, 1), (22, 4), (24, 8), (24, 12),
            (22, 16), (19, 19), (15, 21), (11, 21), (7, 21), (3, 19), (0, 16),
            (-2, 12), (-2, 8), (0, 4), (3, 1)]
    for turn in range(3):
        out.append(hires(((x + 2) // 2, min(max(y, 0), 20))
                         for i, (x, y) in enumerate(ring) if (i + turn) % 3))
    # the jets, from 2 above the runner's feet
    for step in range(4):
        dots = []
        for i in range(12):
            h = noise(i, step)
            down = (h >> 8) % 10
            x = 3 + h % 12 - down // 2
            dots += [(x + a, down + b) for a in (0, 1) for b in (0, 1)]
        out.append(hires(dots))
    # a slam's streaks, and a dash's, which are twice as wide
    out.append(hires((4 + i * 5, (i & 1) * 4 + y) for i in range(4)
                     for y in range(10)))
    out.append(hires((x, 2 + i * 3) for i in range(7)
                     for x in range((i & 1) * 3, (i & 1) * 3 + 14 + i % 3 * 2)))
    # the ring a slam sends out along the trace: ahead, and behind
    for way in (1, -1):
        for step in range(4):
            dots = []
            for i in range(3):
                h = max(8 - (step * 3 + 1) // 2 - i * 2, 1)
                h = h if way > 0 else h // 2 + 1
                x = 10 - i * 5 if way > 0 else i * 5
                dots += [(x + a, 20 - y) for a in (0, 1) for y in range(h)]
            out.append(hires(dots))
    # a crash: the runner in pieces, on sprites twice as large both ways, so
    # that they have somewhere to fly to
    for part in (body, feet[2]):
        for step in range(8):
            burst, dots = 3 + step * 5, {}
            for (x, y), v in part.items():
                h = noise(x, y)
                if h % 40 < burst:
                    continue
                px = x * 2 + ((h >> 8) % 7 - 3) * burst / 4 + 12
                py = y + ((h >> 16) % 7 - 3) * burst / 4 + 10
                dots[int(px / 4), int(py / 2)] = v
            out.append(multi(dots))
    data = b"".join(out)
    assert len(out) <= 48
    return data + bytes(-len(data) % 256)


def halves(inside):
    """Sixteen pixels, as two bytes."""
    v = sum(0x8000 >> x for x in range(16) if inside(x))
    return v >> 8, v & 255


def columns():
    """The track goes by in pairs of columns, and each pair has one place where
    two of its cells meet: f + 2 pixels in. For each kind of meeting (low or
    high before it, times 16; and after it, times 8; and f) what both columns
    have in them: of the upright, and of the line up at +5V."""
    t = {n: [] for n in ("up_l", "up_r", "line_l", "line_r")}
    for before in (0, 1):
        for after in (0, 1):
            for f in range(8):
                x = f + 2
                edge = (x, x + 1) if after > before else \
                    (x - 2, x - 1) if before > after else ()
                a, b = halves(lambda i: i in edge)
                t["up_l"].append(a)
                t["up_r"].append(b)
                a, b = halves(lambda i: after if i >= x else before)
                t["line_l"].append(a)
                t["line_r"].append(b)
    for name, part in (("dot_l", 0), ("dot_r", 1)):
        t[name] = [halves(lambda i: i == f + 2)[part] for f in range(8)]
    t["ghost_at"] = [sum(0x80 >> i for i in range(8) if (i - f - 2) & 3 < 2)
                     for f in range(8)]
    # Bricks are six wide, five into a cell: by how far into a column they
    # are, two kinds of row, each with its two columns.
    for kind, gap in ((1, 4), (2, 1)):
        rows = [halves(lambda i: p <= i < p + 6 and i != p + gap)
                for p in range(8)]
        t["brick%d" % kind] = [r[0] for r in rows] + [r[1] for r in rows]
    return t


EYE_X, EYE_Y, R = 34, 92, 18              # in their core: see draw_core()
EYE_COLS, EYE_ROWS = 6, 5                 # cells, from 2 and 9


def eye():
    """Their core's eye, for each of 8 pixels: bits by columns, and the colours
    of its cells while it is theirs, in two beats, and when it is ours."""
    bits, inks = bytearray(), [bytearray() for _ in range(3)]

    def ring(d):
        return None if d > R * R else 1 if d > 121 else 0 if d > 30 else 2
    for p in range(8):
        for col in range(EYE_COLS):
            for row in range(EYE_ROWS):
                cell = []
                for y in range(8):
                    for x in range(8):
                        dx = (col + 2) * 8 + x - p - EYE_X
                        dy = (row + 9) * 8 + y - EYE_Y
                        cell.append(ring(dx * dx + dy * dy))
                # Two of its colours are all a cell can have. The background
                # is what there is of blue or black, and the rest is one.
                count = {v: cell.count(v) for v in set(cell)}
                dark = max((count.get(v, 0), v is None, v) for v in (None, 0))
                back = dark[2] if dark[0] else None
                fore = [v for v in count if v not in (None, 0)]
                pick = max(fore, key=lambda v: count[v]) if fore else None
                if not fore:                  # blue against black
                    both = len(count) == 2
                    bits += bytes(sum((0x80 >> x) for x in range(8)
                                      if both and cell[y * 8 + x] == 0)
                                  for y in range(8))
                    ink = [(BLACK << 4 | BLUE) if both or None in count
                           else 0] * 3
                else:
                    # if there is no dark in it, the lesser of two is behind
                    if not dark[0] and len(fore) > 1:
                        back = min(fore, key=lambda v: count[v])
                    bits += bytes(sum((0x80 >> x) for x in range(8)
                                      if cell[y * 8 + x] not in (None, 0, back)
                                      ) for y in range(8))
                    ink = []
                    for look in ({None: BLUE, 0: BLACK, 1: LRED, 2: ORANGE},
                                 {None: BLUE, 0: BLACK, 1: LRED, 2: YELLOW},
                                 {None: BLUE, 0: BLACK, 1: LGREEN, 2: WHITE}):
                        ink.append(look[pick] << 4 | look[back])
                for k in range(3):
                    inks[k].append(ink[k])
        bits += bytes(256 - EYE_COLS * EYE_ROWS * 8)
        for k in range(3):
            inks[k] += bytes(2)
    return bytes(bits), [bytes(i) for i in inks]


def for_reu():
    """What dash64.c finds at dash_page: the sprites and then the eye, a page
    of bits for each of its places and one for the three lots of colours."""
    bits, inks = eye()
    look = bytearray(bits)
    for k, lot in enumerate(inks):           # 32 to a place
        look += lot.ljust(256, b"\0")
    return sprites() + bytes(look)


def tables():
    """All of them, for ca65."""
    out = ['\t.segment "LOWDATA"\n']

    def put(name, data):
        out.append("\t.export %s\n%s:\n" % (name, name))
        for i in range(0, len(data), 16):
            out.append("\t.byte %s\n" % ",".join(map(str, data[i:i + 16])))
    for name, data in columns().items():
        put(name, data)
    # nodes along their core's own bus lines, a pair of columns to each
    for n in (0, 1):
        put("node_%d" % n, [sum(0x80 >> i for i in range(8)
                                if (n * 8 - p + i - 4) & 15 < 3)
                            for p in range(8)])
    bits, inks = eye()
    out.append("\t.align 256\n")
    put("eye_bits", bits)
    for k, data in enumerate(inks):
        put("eye_ink%d" % k, data)
    return "".join(out)
