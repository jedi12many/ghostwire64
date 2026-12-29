"""Draws the Sys-Op fight's figures for the C64: the poses are the PC's, from
pc_shell/duel_draw.c, and each becomes up to four multicolour sprites.

    duel_art.py OUT          OUT, for the REU: see below
    duel_art.py OUT SHEET    and a picture of all of it (PPM)

The number of poses and of figures is in duel64.c too.

OUT holds, for each figure, 256 bytes that say where the sprites of each pose
go, and then 256 bytes for each pose: four sprites of 63 bytes (12 dots by 21
lines, two bits a dot) and a spare byte each. "Where" is 8 bytes to a pose: x
and y of each sprite, from the feet's middle to its left edge and from the
floor up to its top line. y is 0 for one that is not there. They face right.
Then come 256 bytes of flashes, four sprites of single dots (flash()), and for
each Sys-Op the place they fight in, 26 cells by 14: 256 bytes to a row, which
are its bits and then its colours.

A dot is two pixels wide and one tall. It is nothing (0), black (1), the
figure's own colour (2), which duel_draw.c picks, or white (3).
"""
import math
import os
import re
import sys

sys.path.append(os.path.join(os.path.dirname(os.path.abspath(__file__)), "stock"))
import dashart                           # noqa: E402

LEFT, WIDE, TALL = 28, 36, 56        # dots left of the feet, across, and lines
SPR_W, SPR_H, SPRITES = 12, 21, 4
NONE, BLACK, OWN, WHITE = 0, 1, 2, 3
J = ("HEAD NECK HIP ELBOW_A HAND_A ELBOW_B HAND_B "
     "KNEE_A FOOT_A KNEE_B FOOT_B").split()
FIGURES = ["BULWARK", "STROBE", "HIVE", "AUDITOR", "ARCHITECT", "RUNNER"]
INKS = [8, 10, 13, 7, 15, 3]
# These leave a sprite for the flash.
THREE = {"P_REEL", "P_FALL", "P_FLAT", "P_GUARD", "P_DUCK", "P_RISE",
         "P_CAST", "P_SHOOT"}


def poses():
    """Every pose of the PC's table, then one between its two steps."""
    text = open("pc_shell/duel_draw.c").read()
    names = re.search(r"enum Pose \{(.*?)P_COUNT", text, re.S).group(1)
    names = re.findall(r"P_\w+", names)
    body = re.search(r"int8_t pose\[P_COUNT\]\[J_COUNT\]\[2\] = \{(.*?)\n\};",
                     text, re.S).group(1)
    n = [int(x) for x in re.findall(r"-?\d+", re.sub(r"/\*.*?\*/", "", body))]
    assert len(n) == len(names) * len(J) * 2, (len(n), len(names))
    out = {}
    for i, name in enumerate(names):
        k = n[i * 22:i * 22 + 22]
        out[name] = {j: (k[2 * m], k[2 * m + 1]) for m, j in enumerate(J)}
    a, b = out["P_STEP1"], out["P_STEP2"]
    out["P_MID"] = {j: ((a[j][0] + b[j][0]) / 2, (a[j][1] + b[j][1]) / 2)
                    for j in J}
    return out


class Art:
    def __init__(self):
        self.dot = [[NONE] * WIDE for _ in range(TALL)]
        self.near = [[0] * WIDE for _ in range(TALL)]
        self.layer = 0                   # 0 far limbs, 1 body, 2 near ones

    def each(self):
        """Row, column, and where the dot's middle is: x forward, y up."""
        for r in range(TALL):
            for c in range(WIDE):
                yield r, c, (c - LEFT / 2) * 2 + 1, TALL - 6 - r + 0.5

    def put(self, inside, color):
        for r, c, x, y in self.each():
            if inside(x, y):
                k = color(r, c) if callable(color) else color
                if k is not None:
                    self.dot[r][c] = k
                    self.near[r][c] = self.layer

    def line(self, a, b, wide, color):
        """Thick, with round ends."""
        self.put(capsule(a, b, wide / 2), color)

    def limb(self, a, b, c, wide, color):
        self.line(a, b, wide, color)
        self.line(b, c, wide, color)

    def box(self, x, y, w, h, color):
        """Its middle, and how big."""
        self.put(lambda px, py: abs(px - x) < w / 2 and abs(py - y) < h / 2,
                 color)

    def ball(self, x, y, w, h, color):
        self.put(lambda px, py: ((px - x) * 2 / w) ** 2 +
                 ((py - y) * 2 / h) ** 2 < 1, color)

    def outline(self):
        """Black round all of it, so that it stands clear of the grid."""
        d, edge = self.dot, []
        for r in range(TALL):
            for c in range(WIDE):
                if d[r][c] == NONE and any(
                        0 <= r + j < TALL and 0 <= c + i < WIDE and
                        d[r + j][c + i] > BLACK
                        for j, i in ((0, 1), (0, -1), (1, 0), (-1, 0))):
                    edge.append((r, c))
        for r, c in edge:
            d[r][c] = BLACK


def capsule(a, b, r):
    ax, ay, dx, dy = a[0], a[1], b[0] - a[0], b[1] - a[1]
    length = dx * dx + dy * dy or 1

    def inside(x, y):
        t = max(0, min(1, ((x - ax) * dx + (y - ay) * dy) / length))
        return (x - ax - t * dx) ** 2 + (y - ay - t * dy) ** 2 < r * r
    return inside


def shade(r, c):
    """The colour in the dark: every other dot of it."""
    return OWN if (r + c) & 1 else BLACK


def between(a, b, t):
    return a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t


def off(p, x, y):
    return p[0] + x, p[1] + y


def limbs(a, p, near, wide):
    k = "_A" if near else "_B"
    ink = OWN if near else shade
    for w, color in ((wide + 3, BLACK), (wide, ink)):
        a.limb(p["HIP"], p["KNEE" + k], p["FOOT" + k], w, color)
    foot = p["FOOT" + k]
    a.line(off(foot, -1, 1), off(foot, 4, 1), 3.4, WHITE if near else ink)
    for w, color in ((wide + 2, BLACK), (wide - 0.6, ink)):
        a.limb(p["NECK"], p["ELBOW" + k], p["HAND" + k], w, color)
    a.ball(*p["HAND" + k], 6.5, 6, WHITE if near else ink)


def figure(name, pose, p):
    a = Art()
    head, neck, hip = p["HEAD"], p["NECK"], p["HIP"]
    flat = neck[1] - hip[1] < 5
    wide = {"BULWARK": 5.4, "STROBE": 3.8, "HIVE": 4.0, "AUDITOR": 4.4,
            "ARCHITECT": 4.8, "RUNNER": 4.4}[name]

    if name == "RUNNER":                 # the tails of the jacket
        fall = 2 if flat else 9
        for i in (0, 1):
            tail = off(hip, -5 - 3 * i, -fall + 3 * i)
            a.line(off(hip, -2, 1), tail, 6, BLACK)
            a.line(off(hip, -2, 1), tail, 3.6, shade)
    if name == "ARCHITECT":              # a cape
        a.line(off(neck, -4, 0), off(hip, -9, -5), 6, shade)
        a.line(off(neck, -4, 0), off(hip, -11, -9), 3, shade)
    limbs(a, p, 0, wide)
    a.layer = 1

    if name == "RUNNER":
        a.line(neck, hip, 13, BLACK)
        a.line(neck, hip, 11, OWN)
        a.line(off(neck, 3, 0), off(hip, 3, 1), 3, BLACK)     # open, on a shirt
        a.line(off(neck, -1, -2), off(hip, -1, 1), 1.6, shade)
        a.ball(*head, 17, 16, BLACK)
        a.line(off(head, -3, 4), off(head, -8, 3), 3, OWN)    # the hood's point
        a.ball(*head, 14, 14, OWN)
        a.ball(*off(head, 2, -0.5), 9, 9, BLACK)              # dark inside, and
        a.box(*off(head, 1, 0.5), 2, 2, WHITE)                # two lights
        a.box(*off(head, 5, 0.5), 2, 2, WHITE)
    elif name == "BULWARK":              # a door with a head
        a.line(neck, hip, 18, BLACK)
        a.line(neck, hip, 16, OWN)
        a.line(off(neck, 1, -2), between(neck, hip, 0.55), 9, BLACK)
        a.line(off(neck, 1, -2), between(neck, hip, 0.55), 5, WHITE)
        a.line(between(neck, hip, 0.8), off(hip, 0, -1), 10, shade)
        a.box(*head, 15, 12, BLACK)
        a.box(*head, 12, 10, OWN)
        a.box(*off(head, 2, 0.5), 8, 3, BLACK)
        a.box(*off(head, 3, 0.5), 2, 1.2, WHITE)
    elif name == "STROBE":               # a rail with a visor
        a.line(neck, hip, 10, BLACK)
        a.line(neck, hip, 7.5, OWN)
        for i in (1, 2, 3):
            x, y = between(neck, hip, i / 4)
            a.box(x, y, 6, 1.2, WHITE)
        a.line(off(head, -2, 3), off(head, -9, 9), 3, WHITE)
        a.ball(*head, 13, 15, BLACK)
        a.ball(*head, 10, 13, OWN)
        a.box(*off(head, 2, 1), 9, 3.2, WHITE)
        a.box(*off(head, 2, -1), 9, 1.2, BLACK)
    elif name == "HIVE":                 # an insect in a lab coat
        a.line(neck, hip, 13, BLACK)
        a.line(neck, hip, 10.5, OWN)
        for i in (0.25, 0.55, 0.85):
            x, y = between(neck, hip, i)
            a.box(x, y, 12, 1.2, BLACK)
        a.line(off(head, 0, 4), off(head, 6, 10), 2.2, OWN)
        a.line(off(head, -1, 4), off(head, -5, 11), 2.2, OWN)
        a.ball(*head, 16, 13, BLACK)
        a.ball(*head, 13, 11, OWN)
        a.ball(*off(head, 3, 0.5), 8, 7, WHITE)
        a.ball(*off(head, 4, 0), 4.5, 3.5, BLACK)
    elif name == "AUDITOR":              # a suit and a hat
        a.line(neck, hip, 13, BLACK)
        a.line(neck, hip, 10.5, shade)
        a.line(off(neck, 2, 0), between(neck, hip, 0.6), 5, WHITE)
        a.line(off(neck, 2, -1), between(neck, hip, 0.55), 2, OWN)
        a.box(*off(head, 0, -1), 13, 11, BLACK)
        a.box(*off(head, 0, -1), 10, 9, WHITE)
        a.box(*off(head, 3, 0), 6, 2.2, BLACK)
        a.box(*off(head, 0, 3.5), 19, 2.2, OWN)
        a.box(*off(head, -0.5, 7), 11, 7, OWN)
        a.box(*off(head, -0.5, 5), 11, 1.2, BLACK)
    else:                                # black ice, and a crown
        a.line(neck, hip, 15, OWN)
        a.line(neck, hip, 12, BLACK)
        a.line(off(neck, 1, 0), off(hip, 1, 0), 2, WHITE)
        for i in (0.3, 0.65):
            x, y = between(neck, hip, i)
            a.box(x, y, 11, 1.2, OWN)
        a.box(*off(head, 0, -0.5), 15, 13, OWN)
        a.box(*off(head, 0, -0.5), 11, 10.5, BLACK)
        a.box(*off(head, 3, 0.5), 8, 2.2, WHITE)
        for i in (-1, 0, 1):
            a.line(off(head, i * 5, 5), off(head, i * 7, 9 if i else 11), 2.6,
                   WHITE)
    a.layer = 2
    limbs(a, p, 1, wide)
    a.outline()
    return a


def pack(art, sprites):
    """Places for so many sprites, that between them have all of it. What is
    worth most goes first: an edge of black is hardly missed, nor much of a
    limb on the far side."""
    dots = {(r, c): 1 if k == BLACK else (4, 14, 20)[art.near[r][c]]
            for r, row in enumerate(art.dot) for c, k in enumerate(row) if k}
    spots = {}
    for y in range(1 - SPR_H, TALL):
        for x in range(1 - SPR_W, WIDE):
            got = frozenset(d for d in dots
                            if y <= d[0] < y + SPR_H and x <= d[1] < x + SPR_W)
            if got and got not in spots:
                spots[got] = (x, y)
    spots = sorted(((sum(dots[d] for d in g), g, at) for g, at in
                    spots.items()), key=lambda s: (-s[0], s[2]))
    total = sum(dots.values())
    beam, best = [(0, frozenset(), ())], (0, frozenset(), ())
    for _ in range(sprites):
        more = {}
        for has, got, at in beam:
            left = [(has + (sum(dots[d] for d in g - got) if got else w), g, p)
                    for w, g, p in spots if has + w > best[0]]
            left.sort(key=lambda s: (-s[0], s[2]))
            for w, g, p in left[:14]:
                more.setdefault(got | g, (w, got | g, at + (p,)))
        if not more:
            break
        beam = sorted(more.values(), key=lambda s: (-s[0], s[2]))[:40]
        if beam[0][0] > best[0] + 6:         # not one more for a few edges
            best = beam[0]
        if best[0] == total:
            break
    lost = [d for d in dots if d not in best[1] and dots[d] > 4]
    return best[2], lost


def make(job):
    name, pose, p = job
    art = figure(name, pose, p)
    places, lost = pack(art, 3 if pose in THREE else SPRITES)
    done, bits, where = set(), bytearray(256), bytearray(8)
    for i, (x, y) in enumerate(places):
        where[2 * i] = (x * 2 - LEFT) & 255
        where[2 * i + 1] = TALL - 6 - y
        for r in range(SPR_H):
            for c in range(SPR_W):
                d = (y + r, x + c)
                if 0 <= d[0] < TALL and 0 <= d[1] < WIDE and d not in done:
                    done.add(d)
                    bits[i * 64 + r * 3 + c // 4] |= (
                        art.dot[d[0]][d[1]] << (6 - 2 * (c % 4)))
    return name, pose, bytes(where), bytes(bits), len(places), len(lost)


def flash():
    """What a hit looks like, in three steps, and one on a guard."""
    out = bytearray()
    for n in range(4):
        bits = bytearray(64)
        for r in range(SPR_H):
            for c in range(24):
                x, y = c - 11.5, r - 10
                far = math.hypot(x, y)
                turn = math.atan2(y, x)
                if n == 3:               # a shield, side on
                    on = 8 < math.hypot(x * 1.5, y) < 10.5 or (
                        abs(x) < 1 and abs(y) < 8)
                else:
                    ray = abs(math.cos(turn * 4 + n * 0.5)) ** (3 + 3 * n)
                    on = ((2.5, 4, 7)[n] - 4 * (n == 2) * (1 - ray) < far and
                          far < (5, 8, 11)[n] * (0.35 + 0.65 * ray))
                    on = on or n < 2 and far < (4, 5)[n]
                if on:
                    bits[r * 3 + c // 8] |= 0x80 >> (c & 7)
        out += bits
    return out


# --- the places --------------------------------------------------------------

BLACK_, WHITE_, RED, CYAN, PURPLE, GREEN, BLUE, YELLOW = range(8)
ORANGE, BROWN, LRED, DGREY, MGREY, LGREEN, LBLUE, LGREY = range(8, 16)
W, H, SKY = 208, 112, 70                 # SKY is the horizon
FLOOR = 98                               # where the feet go: duel64.c
BAYER = (0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5)


class Place:
    def __init__(self):
        self.px = [[0] * W for _ in range(H)]
        self.strict = False              # leave out what a cell has no ink for

    def dot(self, x, y, ink):
        if 0 <= x < W and 0 <= y < H:
            self.px[int(y)][int(x)] = ink

    def line(self, x0, y0, x1, y1, ink):
        n = int(max(abs(x1 - x0), abs(y1 - y0), 1))
        for i in range(n + 1):
            self.dot(round(x0 + (x1 - x0) * i / n),
                     round(y0 + (y1 - y0) * i / n), ink)

    def box(self, x, y, w, h, ink):
        for j in range(h):
            for i in range(w):
                self.dot(x + i, y + j, ink)

    def ground(self, ink, bright):
        """A grid that runs to the horizon, and the glow over that."""
        for y in range(SKY - 12, SKY):
            for x in range(W):
                k = (y - SKY + 12) / 12 * (1.1 - abs(x - 104) / 190)
                if k * k * 11 > BAYER[(y & 3) * 4 + (x & 3)]:
                    self.dot(x, y, ink)
        for y in range(SKY, H):
            for x in range(W):
                self.dot(x, y, 0)
        self.box(0, SKY, W, 2, bright)
        for i in range(-12, 13):
            self.line(104 + i * 11, SKY + 2, 104 + i * 38, H - 2, ink)
        for y in (5, 10, 18, 39):
            self.box(0, SKY + y, W, 1, ink)
        self.box(0, FLOOR, W, 2, bright)
        for y in [*range(64, 72), *range(96, 104)]:    # whole rows of cells
            for x in range(W):
                if self.px[y][x]:
                    self.px[y][x] = bright

    def rows(self):
        """Two colours to a cell: the most of each but black."""
        out = bytearray()
        for cy in range(0, H, 8):
            bits, inks = bytearray(), bytearray()
            for cx in range(0, W, 8):
                n = [0] * 16
                for y in range(cy, cy + 8):
                    for x in range(cx, cx + 8):
                        n[self.px[y][x]] += 1
                order = sorted(range(16), key=lambda k: (-n[k], k))
                a, b = [k for k in order if n[k]][:2] + [0] * (
                    2 - len([k for k in order if n[k]][:2]))
                if n[0] and 0 not in (a, b):
                    b = 0                        # black has to stay
                ink, under = (a, b) if b == 0 or a > b else (b, a)
                if a == 0:
                    ink, under = b, 0
                for y in range(cy, cy + 8):
                    v = 0
                    for x in range(cx, cx + 8):
                        k = self.px[y][x]
                        v = v << 1 | (k != 0 if under == 0 and not self.strict
                                      else k == ink)
                    bits.append(v)
                inks.append(ink << 4 | under)
            out += (bits + inks).ljust(256, b"\0")
        return bytes(out)


def bulwark():
    """Kurogane: a gate of black iron in a wall of fire bricks."""
    a = Place()
    for row in range(12):
        for x in range(-16, W, 16):
            x0, y0 = x + (8 if row & 1 else 0), row * 6
            for y in range(y0 + 1, y0 + 6):
                for i in range(x0 + 1, x0 + 16):
                    edge = y == y0 + 1 or i == x0 + 1
                    far = abs(i - 104) / 104
                    if edge or (i + y & 1 and (x0 * 7 + row * 5) % 11 < 4 and
                                far > 0.4):
                        a.dot(i, y, RED)
    a.box(56, 0, 96, SKY, 0)
    for x, w in ((60, 10), (138, 10)):       # posts, and two beams
        a.box(x, 14, w, SKY - 14, ORANGE)
        a.box(x + 2, 14, w - 4, SKY - 14, 0)
        a.box(x + 4, 14, 2, SKY - 14, ORANGE)
    for y, x, h in ((3, 48, 7), (20, 56, 5)):
        a.box(x, y, W - 2 * x, h, ORANGE)
        a.box(x + 2, y + 2, W - 2 * x - 4, h - 4, 0)
    for i in range(7):                       # what it keeps shut
        a.box(76 + i * 9, 27, 2, SKY - 27, RED)
    a.box(72, 40, 64, 2, RED)
    a.box(72, 54, 64, 2, RED)
    a.ground(RED, ORANGE)
    return a


def strobe():
    """Aether-Synth: a sun that is a beat."""
    a = Place()
    for i in range(W):                       # two waves, out of step
        for k, ink in ((0, BLUE), (1, PURPLE)):
            tall = 8 + 13 * abs(i - 104) / 104
            y = 34 + 12 * k + tall * math.sin(i / 9 + k * 2.2)
            y1 = 34 + 12 * k + tall * math.sin((i + 1) / 9 + k * 2.2)
            a.line(i, y, i, y1, ink)
    for y in range(SKY):
        for x in range(W):
            d = math.hypot(x + 0.5 - 104, y + 0.5 - 44)
            if d < 41:
                a.dot(x, y, 0)
            if d < 38:
                ink = (YELLOW if y < 24 else ORANGE if y < 32 else LRED
                       if y < 48 else PURPLE)
                gap = (y - 20) / 13
                if y < 22 or y % 8 >= gap + 1:
                    a.dot(x, y, ink)
    a.ground(PURPLE, LRED)
    return a


def hive():
    """Vanguard: cells, and some of them are full."""
    a = Place()
    for y in range(SKY):
        for x in range(W):
            best = sorted((math.hypot(x - cx, (y - cy) * 1.05), cx, cy)
                          for cx, cy in hexes(x, y))[:2]
            edge = best[1][0] - best[0][0]
            _, cx, cy = best[0]
            kind = (cx * 5 + cy * 3) % 17
            r = math.hypot(cx - 104, cy - 34)
            if edge < 1.7:                       # grey: whoever stands in
                a.dot(x, y, DGREY)               # front of it is green
            elif kind < 5 and r > 24 and best[0][0] < 7:
                if (x + y) & 1 or best[0][0] < 3 and kind < 2:
                    a.dot(x, y, GREEN if kind else LGREEN)
    for y in range(SKY):                     # and one that looks at you
        for x in range(W):
            d = abs(x + 0.5 - 104) / 34 + ((y + 0.5 - 34) / 20) ** 2
            if d < 1.12:
                a.dot(x, y, 0)
            if 0.9 < d < 1.04 or d < 1 and 8 < math.hypot(
                    x + 0.5 - 104, y + 0.5 - 34) < 14:
                a.dot(x, y, LGREEN)
            if math.hypot(x + 0.5 - 104, y + 0.5 - 34) < 4:
                a.dot(x, y, YELLOW)
    a.ground(GREEN, LGREEN)
    return a


def hexes(x, y):
    row = round(y / 14)
    for j in (row - 1, row, row + 1):
        step = 8 if j & 1 else 0
        i = round((x - step) / 16)
        for k in (i - 1, i, i + 1):
            yield k * 16 + step, j * 14 + 6


def auditor():
    """Omni-Bank: towers of money, and a line that only goes up."""
    a = Place()
    a.strict = True
    tall = (22, 34, 28, 44, 30, 20, 38, 52, 40, 26, 46, 60, 50)
    for i, h in enumerate(tall):
        x, top = i * 16, SKY - h
        a.box(x + 1, top, 14, h, BROWN)
        a.box(x + 2, top + 1, 12, h - 1, 0)
        for y in range(top + 3, SKY, 4):
            for k in range(3):
                if (x * 3 + y * 7 + k * 5) % 11 < 5:
                    a.box(x + 3 + k * 4, y, 2, 2,
                          BROWN if (y + k) % 3 else ORANGE)
    last = None
    for i, h in enumerate(tall):
        x, y = i * 16 + 8, max(4, SKY - 24 - i * 3 - h // 3)
        if last:
            a.line(*last, x, y, YELLOW)
            a.line(last[0], last[1] + 1, x, y + 1, YELLOW)
        a.box(x - 1, y - 1, 4, 4, YELLOW)
        last = (x, y)
    a.ground(BROWN, YELLOW)
    return a


def architect():
    """Nobody's: a pyramid, and what is at the top of it."""
    a = Place()
    for i in range(24):                      # traces, in from both sides
        y = 3 + i * 2.9
        stop = 104 - (y + 14) * 0.95 - 10
        if i % 3 == 1:
            for side in (0, 1):
                x0, x1 = (0, stop) if not side else (W - 1, W - 1 - stop)
                bend = x0 + (x1 - x0) * (0.3 + 0.13 * (i % 5))
                y1 = y + (3 if i & 1 else -3)
                a.line(x0, y, bend, y, BLUE)
                a.line(bend, y, bend + (3 if x1 > x0 else -3), y1, BLUE)
                a.line(bend + (3 if x1 > x0 else -3), y1, x1, y1, BLUE)
                a.box(int(x1) - 1, int(y1) - 1, 3, 3, LBLUE)
    for y in range(28, SKY):                 # courses of blocks
        half = (y - 4) * 0.95
        for x in range(int(104 - half), int(104 + half) + 1):
            course = y // 8
            edge = y % 8 == 0 or (x + course * 9) % 22 == 0
            side = min(x - 104 + half, 104 + half - x) < 2
            lit = x < 104 and (x + y) & 1 and (x * 3 + course * 7) % 5 < 2
            a.dot(x, y, LBLUE if side else BLUE if edge or lit else 0)
    for y in range(2, 27):                   # and the top of it, adrift
        half = (y - 2) * 0.95
        for x in range(int(104 - half), int(104 + half) + 1):
            side = min(x - 104 + half, 104 + half - x) < 2 or y > 24
            a.dot(x, y, CYAN if side else 0)
    for y in range(12, 24):
        for x in range(90, 119):
            d = abs(x + 0.5 - 104) / 11 + ((y + 0.5 - 18) / 5) ** 2
            if d < 1:
                a.dot(x, y, CYAN if math.hypot(x + 0.5 - 104, y + 0.5 - 18) > 3
                      else 0)
    a.ground(BLUE, LBLUE)
    return a


def places_picture(path, some):
    pal = palette()
    with open(path, "wb") as f:
        f.write(b"P6 %d %d 255\n" % (W, (H + 4) * len(some)))
        for rows in some:
            for y in range(H):
                part = rows[y // 8 * 256:]
                for x in range(W):
                    on = part[x // 8 * 8 + y % 8] >> (7 - x % 8) & 1
                    k = part[208 + x // 8]
                    f.write(bytes(pal[k >> 4 if on else k & 15]))
            f.write(bytes((60, 60, 60)) * W * 4)


def palette():
    return [(0, 0, 0), (255, 255, 255), (136, 57, 50), (103, 182, 189),
            (139, 63, 150), (85, 160, 73), (64, 49, 141), (191, 206, 114),
            (139, 84, 41), (87, 66, 0), (184, 105, 98), (80, 80, 80),
            (120, 120, 120), (148, 224, 137), (120, 105, 196), (159, 159, 159)]


def sheet(path, all_of_it, count):
    """The sprites, put back together over a bit of grid."""
    pal = palette()
    w, h = 76, 60
    img = [[(26, 20, 60) if x % w == 0 or y % h == h - 5 else (0, 0, 0)
            for x in range(w * count)] for y in range(h * len(FIGURES))]
    for n, (_, _, where, bits, _, _) in enumerate(all_of_it):
        fx, fy = n % count * w + 34, n // count * h + h - 5
        ink = INKS[n // count]
        for i in reversed(range(SPRITES)):
            if not where[2 * i + 1]:
                continue
            x0 = where[2 * i] - (256 if where[2 * i] > 127 else 0)
            for r in range(SPR_H):
                for c in range(SPR_W):
                    k = bits[i * 64 + r * 3 + c // 4] >> (6 - 2 * (c % 4)) & 3
                    y, x = fy - where[2 * i + 1] + r, fx + x0 + 2 * c
                    if k and 0 <= y < len(img) and 0 <= x < len(img[0]) - 1:
                        img[y][x] = img[y][x + 1] = pal[(0, 0, ink, 1)[k]]
    with open(path, "wb") as f:
        f.write(b"P6 %d %d 255\n" % (len(img[0]), len(img)))
        for row in img:
            f.write(bytes(v for px in row for v in px))


def main():
    from multiprocessing import Pool
    p = poses()
    jobs = [(f, name, p[name]) for f in FIGURES for name in p]
    with Pool() as pool:
        got = pool.map(make, jobs, 4)
    out = bytearray()
    for i in range(0, len(got), len(p)):
        part = got[i:i + len(p)]
        out += b"".join(g[2] for g in part).ljust(256, b"\0")
        out += b"".join(g[3] for g in part)
    out += flash()
    some = [f().rows() for f in (bulwark, strobe, hive, auditor, architect)]
    out += b"".join(some)
    out += dashart.for_reu()                 # the last of it: dash_page
    with open(sys.argv[1], "wb") as f:
        f.write(out)
    print("the fight: %d poses in %d sprites, %d dots short, %dK" %
          (len(got), sum(g[4] for g in got), sum(g[5] for g in got),
           len(out) // 1024))
    if len(sys.argv) > 2:
        sheet(sys.argv[2], got, len(p))
        places_picture(sys.argv[2] + ".places.ppm", some)


if __name__ == "__main__":
    main()
