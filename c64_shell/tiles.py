"""Turn tiles.txt and bar.txt into C: a function for each room, with its art
beside it, as a page of the C64's memory can only read what is its own.

    python c64_shell/tiles.py OUT.c
"""
import math
import sys

INK = ".wrcpgbyonldmGBL"
ROOMS = ("alley garage yard lobby hall stairs office lab suite servers roof "
         "vault rigs doors").split()
# What a room's pieces are asked for by; see scene.c.
PIECES = "raised tall tallodd low lowa lowb front back walls sides".split()


def fail(why):
    raise SystemExit("C64 art: " + why)


def cells(name, rows):
    """A tile as four cells, each eight bytes and a byte of two colours."""
    out = []
    for cy in (0, 8):
        for cx in (0, 8):
            out.append(cell(name, [r[cx:cx + 8] for r in rows[cy:cy + 8]]))
    return out


def round_door():
    """The vault's own door, three squares by three."""
    rows = [["."] * 48 for _ in range(48)]
    for y in range(48):
        for x in range(48):
            dx, dy = x - 25.5, y - 23.5
            r, a = math.hypot(dx, dy), math.atan2(dy, dx)
            ch = "."
            if r < 23.5:
                ch = "d"
            if 19 < r < 21.5 or 9 < r < 11.5:
                ch = "m"
            if 11.5 <= r <= 19 and abs(math.sin(a * 4)) < 0.2:
                ch = "m"                     # the bolts
            if r < 5:
                ch = "m"
            rows[y][x] = ch
    for cy in range(0, 48, 8):               # two colours to a cell
        for cx in range(0, 48, 8):
            got = [rows[y][x] for y in range(cy, cy + 8)
                   for x in range(cx, cx + 8)]
            if len(set(got)) == 3:
                for y in range(cy, cy + 8):
                    for x in range(cx, cx + 8):
                        if rows[y][x] == "d":
                            rows[y][x] = "."
                        elif rows[y][x] == "m":
                            rows[y][x] = "d"
    return [["".join(rows[y + i][x:x + 16]) for i in range(16)]
            for y in (0, 16, 32) for x in (0, 16, 32)]


def read(path):
    tiles, rooms, room = {}, {}, None
    lines = [x.rstrip("\n") for x in open(path)]
    i = 0
    while i < len(lines):
        words = lines[i].split()
        i += 1
        if not words or words[0][0] == "#":
            continue
        if words[0] == "tile":
            rows = [x.strip() for x in lines[i:i + 16]]
            i += 16
            rows = [r + r[::-1] if len(r) == 8 else r for r in rows]
            if len(rows) != 16 or any(len(r) != 16 or set(r) - set(INK)
                                      for r in rows):
                fail("%s is not 16 by 16: %s" % (words[1], [
                    (n + 1, r) for n, r in enumerate(rows) if len(r) != 16]))
            tiles[words[1]] = cells(words[1], rows)
        elif words[0] == "room":
            room = rooms[words[1]] = {"map": "", "floor": {}, "moves": [],
                                      "at": [255, 255]}
        elif words[0] == "map":
            room["map"] += words[1]
        elif words[0] == "round":
            for n, rows in enumerate(round_door()):
                tiles["round%d" % n] = cells("round", rows)
                room["floor"][str(n)] = "round%d" % n
        elif words[0] == "moves":
            room["moves"].append((int(words[1]), words[2:]))
        elif len(words[0]) == 1:
            room["floor"][words[0]] = words[1]
        elif words[0] == "low" and words[1].isdigit():
            which = "lowb" if "lowa" in room else "lowa"
            room["at"][which == "lowb"] = int(words[1])
            room[which] = words[2:]
        elif words[0] == "tall" and words[1] == "odd":
            room["tallodd"] = words[2:]
        else:
            room[words[0]] = words[1:]
    return tiles, rooms


def cell(name, part):
    """Eight lines of eight as eight bytes, and a byte of two colours."""
    used = sorted(set("".join(part)), key=INK.index)
    if len(used) > 2:
        fail("%s has %s in one cell" % (name, "".join(used)))
    return ([sum((ch != used[0]) << (7 - i) for i, ch in enumerate(r))
             for r in part],
            INK.index(used[-1]) << 4 | INK.index(used[0]))


def read_bar(path):
    lines = [x.strip() for x in open(path) if x[0] not in "#\n" or
             set(x.strip()) <= set("#.") and len(x) > 20]
    at = lines.index("cells") + 1
    rows = lines[at:at + 56]
    if any(len(r) != 208 for r in rows):
        fail("the bar is not 208 across")
    got = [cell("the bar at %d, %d" % (x, y), [r[x:x + 8] for r in
                                               rows[y:y + 8]])
           for y in range(0, 56, 8) for x in range(0, 208, 8)]
    sprites, i = [], at + 56
    while i < len(lines):
        _, x, y, ink = lines[i].split()
        bits = "".join(lines[i + 1:i + 22])
        if len(bits) != 24 * 21:
            fail("a sprite of the bar is not 24 by 21")
        sprites.append(([int(x), int(y), INK.index(ink)],
                        [int(bits[k:k + 8].replace("#", "1")
                             .replace(".", "0"), 2)
                         for k in range(0, len(bits), 8)]))
        i += 22
    return got, sprites


def write_bar(got, sprites):
    return """
void bar_cells(uint8_t col, uint8_t row)
{
    static const uint8_t bits[182][8] = {
%s
    };
    static const uint8_t ink[182] = { %s };
    uint8_t i, x = 0;

    for (i = 0; i < 182; ++i) {
        gfx_cell_put(col + x, row, bits[i], ink[i]);
        if (++x == 26) {
            x = 0;
            ++row;
        }
    }
}

void bar_sprites(int x, int y)
{
    static const uint8_t at[%d][3] = {
%s
    };
    static const uint8_t bits[%d][63] = {
%s
    };
    uint8_t i;

    for (i = 0; i < %d; ++i) {
        memcpy(spr_new(i, x + at[i][0], y + at[i][1], at[i][2]), bits[i], 63);
    }
}
""" % (table([g[0] for g in got]), ", ".join(str(g[1]) for g in got),
       len(sprites), table([s[0] for s in sprites]), len(sprites),
       table([s[1] for s in sprites]), len(sprites))


def table(rows):
    return ",\n".join("        { %s }" % ", ".join(map(str, r)) for r in rows)


def write(tiles, rooms, bar, path):
    out = ["/* Made by tiles.py from tiles.txt and bar.txt. */\n"
           '#include "tiles.h"\n\n#include "gfx.h"\n#include "shell64.h"\n']
    for name in ROOMS:
        room, used = rooms[name], []

        def number(tile):
            if tile not in tiles:
                fail("there is no tile " + tile)
            if tile not in used:
                used.append(tile)
            return used.index(tile)

        if name == "doors":
            room["map"] = "." * 60
            room["floor"]["."] = "doorshut"
        if len(room["map"]) != 60:
            fail("the map of %s has %d squares" % (name, len(room["map"])))
        floor = [number(room["floor"][ch]) for ch in room["map"]]
        pieces = []
        for k in PIECES:
            some = room.get(k) or room.get("tall" if k == "tallodd" else
                                           "low") or ["doorshut"
                                                      if name == "doors"
                                                      else "blank"]
            pieces.append([number(some[n % len(some)]) for n in range(4)])
        moves = [[at] + [number(some[n % len(some)]) for n in range(4)]
                 for at, some in room["moves"]] + [[255, 0, 0, 0, 0]]
        data = [sum((c[0] for c in tiles[t]), []) + [c[1] for c in tiles[t]]
                for t in used]
        out.append("""
static void %s(uint8_t what, uint8_t at, uint8_t turn)
{
    static const uint8_t tile[%d][36] = {
%s
    };
    static const uint8_t floor[60] = { %s };
    static const uint8_t piece[%d][4] = {
%s
    };
    static const uint8_t move[%d][5] = {
%s
    };

    FETCH_TILE(%d, %d)
}
""" % (name, len(used), table(data), ", ".join(map(str, floor)), len(PIECES),
            table(pieces), len(moves), table(moves), *room["at"]))
    out.append("""
void tile_fetch(uint8_t place, uint8_t what, uint8_t at, uint8_t turn)
{
    switch (place) {
%s    }
}
""" % "".join("    %s: %s(what, at, turn); break;\n" %
              ("case %d" % n if n < len(ROOMS) - 1 else "default", name)
              for n, name in enumerate(ROOMS)))
    out.append(write_bar(*bar))
    with open(path, "w") as f:
        f.write("".join(out))


if __name__ == "__main__":
    write(*read("c64_shell/tiles.txt"), read_bar("c64_shell/bar.txt"),
          sys.argv[1])
