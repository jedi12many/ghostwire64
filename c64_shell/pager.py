"""Builds the C64 program: the whole game is far larger than its memory, so the
code is cut into pages of a few K that live in the REU and are brought in when
something in them is called.

    pager.py build           build/c64/ghostwire.prg and .reu
    pager.py layout TRACE    rewrite layout.txt from a recording of play
                             (see profile.c and place.c)

A page holds functions, together with their constants, and always comes in at
the same address, so what is on it can point at the rest of it. A call to
another page goes through a stub in the program (start.s, farcall). What has
to hold for that to work is checked here:

  * Variables never leave memory. Those that a function only needs while it
    runs share their place with those of functions it can never meet (overlay).
  * A constant's address must not reach another page. The stub of a function
    that takes strings copies them to memory first. Those that take more than
    that, or a format, are either copied into every page that calls them
    (CLONES) or stay in memory (RESIDENT).
  * Functions that return a string have it copied by their stub. One that
    leaves it in a struct has to copy it there itself.
"""
import glob
import os
import re
import shutil
import struct
import subprocess
import sys

import asmunits

sys.path.append(os.path.join(os.path.dirname(os.path.abspath(__file__)), "stock"))
import dashart                           # noqa: E402

OUT = "build/c64"
WINDOW, WINDOW_END, GRAIN, PAGE_MAX = 0x8000, 0xC000, 256, 2560
SEARCHES = 6                             # layouts to try at once
HIGH, HIGH_END = 0xE000, 0xFFF9
TAPE, TAPE_END = 0x0334, 0x03C0  # tape buffer; the rest is start.s's IRQ_STACK
LOW, LOW_END = 0x0801, 0x5AC0    # five sprites, then the colours on show
STACK = 0x280
LAYOUT = "c64_shell/layout.txt"
DUEL = OUT + "/duel.bin"         # the fight's art, after the pages in the REU
# What draw64.c keeps behind it all, by 256 bytes; the last few of 1M are
# where start.s tries out how large the REU is.
KEPT, REU_END = 288 + 24 * 9 + 4, 4088
REU_WRAP = 2048                  # one copy cannot go over a 512K line: what
                                 # comes after it is from 512K further back

SOURCES = """
core/campaign.c core/duel.c core/field.c core/hub.c core/mission.c core/procgen.c
core/risk.c core/story.c core/story_maps.c core/sysop.c core/talk.c
bit_jumper/core/bit_jumper_core.c bit_jumper/core/sid_audio.c
pc_shell/hub_ui.c pc_shell/hub_tiles.c pc_shell/card.c
pc_shell/mission_ui.c pc_shell/mission_card.c pc_shell/mission_draw.c
pc_shell/duel_draw.c pc_shell/scene.c pc_shell/deaddrop.c pc_shell/garage.c pc_shell/hud.c
pc_shell/portrait.c pc_shell/title.c bit_jumper/pc_shell/draw_pane.c
c64_shell/main64.c c64_shell/disk64.c c64_shell/draw64.c
c64_shell/duel64.c c64_shell/dash64.c build/c64/tiles.c
""".split()
INCLUDES = ["core", "bit_jumper/core", "pc_shell", "bit_jumper/pc_shell",
            "c64_shell"]

# In memory all the time: what the interrupt runs, what the disk needs, and
# the printing that everything passes its strings to.
# Run once at the start, then written over by variables.
INIT = {"_load_pages", "_stop__main64", "_picture_on__main64"}
# On page 1 with disk.s.
DISK_FILE = "disk64"
# Variables used only between pictures: they go where the next picture is
# drawn, which also keeps the disk's buffer out from under the KERNAL.
SCRATCH = {"_disk_buf__disk64", "_io_campaign__campaign",
           "M0001__payload_size__campaign", "M0001__hub_ui_init",
           "_filed__hub_ui"}
SCRATCH_AT, SCRATCH_SIZE = 0xC000, 0x1000
# Variables that lie in another, larger one, as the two are never needed at once:
# a run starts the dash from nothing, and portrait_draw() puts back what it
# finds. The title's rain starts afresh when you come back to it.
SHARE = {"_bj": "_art__portrait", "M0001__rain__title": "_art__portrait"}
# And the Dead Drop's menu lies where the job's data goes: it is built afresh on
# coming back, and the job starts from nothing.
JOB = ("_menu__hub_ui", "_app__main64")
RESIDENT = set("""
_main
_sid_audio_tick _sid_audio_sfx
_add__hub_ui _info__hub_ui _say__hub_ui _line__hub_ui _set_title__hub_ui
_say__mission_ui _row__mission_ui
_text__mission_draw _textf__mission_draw _scr__mission_draw _scr__hud
_ui_tiny _ui_text
""".split())
# Copied into each page that calls them.
CLONES = set("""
_story_mission _story_map _spot_at__mission _look_for__portrait
_gfx_text_big _advise__hub_ui _answer__hub_ui _glyph3__mission_draw
_copy_name__campaign _campaign_specialty _campaign_driver_set
_campaign_knows _campaign_knows_driver
_centred__draw_pane _ptext__draw_pane _text_centered__title
_text_right__title _text_strip__title _blocks__title
_word__scene _money__mission_draw _level_up__mission_draw
_crew_line__mission_draw _icon__mission_draw _face__mission_draw
_portrait__mission_draw _tiny__mission_draw _hud_top _hud_tabs
_text__duel_draw _middle__duel_draw _title__duel_draw
_spr_new _spr_bits _mission_ui_spot _mission_ui_playing _mission_ui_leading
_mission_duel_due
""".split())
CLONE_MAX = 60                  # anything this small is worth copying
# Looked at by hand: the constant fetched just before is not what is passed.
CHECKED = {("_runner__portrait", "_body__portrait"),
           ("_runner__portrait", "_mouth__portrait"),
           ("_campaign_ram", "_campaign_cyber"),
           ("_land_blow__duel", "_touches__duel")}
LOCAL = re.compile(r"M[0-9A-F]{4}__(\w+)$")


def run(*cmd):
    if subprocess.run(cmd).returncode:
        raise SystemExit("failed: " + " ".join(cmd[:6]))


def lasting(src):
    """The functions with variables that C calls static and that start at 0.
    All locals are (-Cl), so in the assembly they look the same."""
    got, tag = set(), os.path.basename(src)[:-2]
    text = re.sub(r"/\*.*?\*/", "", open(src).read(), flags=re.S)
    for m in re.finditer(r"^[a-z][^;{}()]*?\b(\w+)\([^;{]*?\)\n\{(.*?)\n\}",
                         text, re.M | re.S):
        if re.search(r"\bstatic\s+(?!const\b)[^=;]*;", m.group(2)):
            got |= {m.group(1), "%s__%s" % (m.group(1), tag)}
    return got


def compile_all():
    """Every C file to assembly, as many at once as there are."""
    os.makedirs(OUT + "/s", exist_ok=True)
    os.makedirs(OUT + "/pages", exist_ok=True)
    jobs, paths = [], []
    for src in SOURCES:
        path = "%s/s/%s.s" % (OUT, os.path.basename(src)[:-2])
        paths.append(path)
        jobs.append((src, subprocess.Popen(
            ["cc65", "-t", "none", "-O", "-Cl", "-DGW_C64",
             "-W", "-unused-param"] +
            [x for d in INCLUDES for x in ("-I", d)] + ["-o", path, src],
            stderr=subprocess.PIPE, text=True)))
    for src, job in jobs:
        err = "".join(x + "\n" for x in job.communicate()[1].splitlines()
                      if "Shift count" not in x)
        sys.stderr.write(err)
        if job.returncode:
            raise SystemExit("cc65 failed on " + src)
    units = []
    for path in paths:
        units += asmunits.parse(path)
    asmunits.measure(units, OUT)
    keep = set().union(*(lasting(src) for src in SOURCES))
    units = {u.name: u for u in units}
    for u in units.values():
        m = LOCAL.match(u.name)
        u.brief = bool(m and u.kind == "bss" and m.group(1) not in keep and
                       u.name not in SCRATCH)
    return units


class Program:
    def __init__(self, units):
        self.u = units
        live, todo = set(), ["_main", "_load_pages", "_sid_audio_tick",
                             "_sid_flags"]
        while todo:
            n = todo.pop()
            if n in units and n not in live:
                live.add(n)
                todo += units[n].refs
        self.code = {n for n in live if units[n].kind == "code"}
        self.vars = [units[n] for n in sorted(live)
                     if units[n].kind in ("data", "bss")]
        self.resident = self.code & RESIDENT
        # The interrupt's whole family stays too.
        todo = ["_sid_audio_tick"]
        while todo:
            n = todo.pop()
            if n in self.code:
                self.resident.add(n)
                todo += units[n].refs
        self.resident |= INIT
        self.clones = {n for n in self.code - self.resident
                       if n in CLONES or units[n].size <= CLONE_MAX}
        self.paged = sorted(self.code - self.resident - self.clones)

    def wants(self, name):
        """The constants and copied functions that go where this one goes."""
        got, todo = set(), [name]
        while todo:
            for r in self.u[todo.pop()].refs:
                if r in self.u and r not in got and (
                        self.u[r].kind == "ro" or r in self.clones):
                    got.add(r)
                    todo.append(r)
        got.discard(name)
        return got

    def size(self, names):
        extra = set().union(*(self.wants(n) for n in names))
        return sum(self.u[n].size for n in set(names) | extra)

    def callees(self, name):
        """What it calls on other pages, by way of its copies too."""
        got = set()
        for n in {name} | self.wants(name):
            got |= {r for r in self.u[n].refs if r in self.paged_set}
        return got


def job_at():
    """How far into the program's one HubApp its MissionUi is, and its size."""
    path = OUT + "/s/job_at"
    with open(path + ".c", "w") as f:
        f.write('#include <stddef.h>\n#include "hub_ui.h"\nconst unsigned v[] = '
                '{ offsetof(HubApp, mission), sizeof(MissionUi) };\n')
    run("cc65", "-t", "none", "-DGW_C64",
        *[x for d in INCLUDES for x in ("-I", d)], "-o", path + ".s",
        path + ".c")
    return [int(x, 16) for x in re.findall(r"\.word\s+\$(\w+)",
                                           open(path + ".s").read())]


def overlay(prog):
    """{variable: where}, and the size of it all. A function's own variables go
    after those of everything that can be waiting for it to return."""
    u, brief = prog.u, {}
    apart = set(INIT)                   # the interrupt's, and before there is
    todo = ["_sid_audio_tick"] + sorted(INIT)               # any memory
    while todo:
        n = todo.pop()
        if n in prog.code:
            apart.add(n)
            todo += [r for r in u[n].refs if r not in apart]
    for v in prog.vars:
        if v.brief:
            f = "_" + LOCAL.match(v.name).group(1)
            if f in prog.code and f not in apart:
                brief.setdefault(f, []).append(v)
    calls = {}
    for n in prog.code:
        got, todo = set(), [n]          # by way of tables of functions too
        while todo:
            for r in u[todo.pop()].refs:
                if r in prog.code:
                    got.add(r)
                elif r in u and u[r].kind in ("ro", "data") and r not in got:
                    got.add(r)
                    todo.append(r)
        calls[n] = {r for r in got if r in prog.code}
        for line in u[n].lines:
            m = re.search(r"#[<>]\((_\w+)", line)
            if m and m.group(1) in prog.code:
                raise SystemExit("%s hands on %s: overlay cannot tell who "
                                 "calls it" % (n, m.group(1)))
    # Functions that call each other round in a ring count as one.
    order, low, ring, stack, ring_of = {}, {}, set(), [], {}

    def visit(n):
        order[n] = low[n] = len(order)
        stack.append(n)
        ring.add(n)
        for r in calls[n]:
            if r not in order:
                visit(r)
                low[n] = min(low[n], low[r])
            elif r in ring:
                low[n] = min(low[n], order[r])
        if low[n] == order[n]:
            some = []
            while not some or some[-1] != n:
                some.append(stack.pop())
                ring.discard(some[-1])
            for r in some:
                ring_of[r] = tuple(sorted(some))
            rings.append(ring_of[n])
    rings = []
    sys.setrecursionlimit(10000)
    for n in sorted(prog.code):
        if n not in order:
            visit(n)
    start, where, most = {}, {}, 0
    for some in reversed(rings):        # callers first
        at = start.get(some, 0)
        for n in some:
            for v in sorted(brief.get(n, []), key=lambda v: v.name):
                where[v.name] = at
                at += v.size
        most = max(most, at)
        for n in some:
            for r in calls[n]:
                if ring_of[r] != some:
                    start[ring_of[r]] = max(start.get(ring_of[r], 0), at)
    return where, most


def read_layout(prog):
    """[(offset, [functions])]. Anything the file does not know goes at the
    end; anything it has that is gone is dropped."""
    pages, seen = [], set()
    if os.path.exists(LAYOUT):
        for line in open(LAYOUT):
            w = line.split()
            if w[0] == "page":
                pages.append((int(w[1]), []))
            elif w[0] in prog.paged and w[0] not in seen:
                pages[-1][1].append(w[0])
                seen.add(w[0])
    disk = [n for n in prog.paged if prog.u[n].source == DISK_FILE]
    seen |= set(disk)
    out = [(0, disk)]
    for at, names in pages:
        names = [n for n in names if n not in disk]
        while names:                    # one that outgrew itself is split
            part = list(names)
            while len(part) > 1 and prog.size(part) > PAGE_MAX * 2:
                part.pop()
            out.append((at, part))
            names = names[len(part):]
    rest = [n for n in prog.paged if n not in seen]
    if rest:
        print("%d functions are not in %s: run make c64-layout (%s)" %
              (len(rest), LAYOUT, " ".join(rest[:4])))
    at = 0
    while rest:
        part = [rest.pop(0)]
        while rest and prog.size(part + rest[:1]) <= PAGE_MAX:
            part.append(rest.pop(0))
        out.append((at, part))
        at = (at + 4096) % (WINDOW_END - WINDOW)
    fixed = []
    for at, names in out:
        room = -(-(prog.size(names) + 32) // GRAIN) * GRAIN
        fixed.append((min(at, WINDOW_END - WINDOW - room), names))
    return fixed


def check(prog, page_of):
    """The rules at the top. {function: where its strings are on the C stack}
    for those that need them copied."""
    bad, takes, places = 0, take_constants(prog), string_places(prog)
    copied = {}
    for n in prog.paged:
        used = {n} | prog.wants(n)
        for m in used:
            u = prog.u[m]
            if u.kind != "code":
                continue
            const = False
            for line in u.lines:
                a = re.search(r"#<\((\w+)", line)
                if a and a.group(1) in prog.u and \
                        prog.u[a.group(1)].kind == "ro":
                    const = True
                j = re.search(r"\tj(?:sr|mp)\s+(_\w+)", line)
                if j:
                    r = j.group(1)
                    if const and r in prog.paged_set and r in takes and \
                            page_of[r] != page_of[n] and \
                            (m, r) not in CHECKED:
                        if r in places:
                            copied[r] = places[r]
                            const = False
                            continue
                        print("%s may pass a constant to %s" % (m, r))
                        bad += 1
                    const = False
    for src in SOURCES:
        for m in re.finditer(r"^.*(?:->|\.)(?:%s)(?:\[[^]]*\])? = \w+_names?\[.*"
                             % "|".join(string_fields()), open(src).read(),
                             re.M):
            print("%s hands on a constant: %s" % (src, m.group(0).strip()))
            bad += 1
        for m in re.finditer(r'^ +(?:case \w+: +|default: +)?\*\w+ = [^;]*?"',
                             open(src).read(), re.M):
            print("%s hands on a constant: %s" % (src, m.group(0).strip()))
            bad += 1
    if bad:
        raise SystemExit("%d calls would break: see CLONES in pager.py" % bad)
    return copied


def string_fields():
    """The fields of structs that point at strings."""
    text = "".join(open(f).read() for d in INCLUDES
                   for f in glob.glob(d + "/*.h"))
    return sorted(set(re.findall(r"^ +const char \*(\w+)(?:\[\w+\])?;", text,
                                 re.M)))


def take_constants(prog):
    """The functions with a parameter that could point at a constant. Those
    left out here are only ever given variables."""
    got = set()
    for src in SOURCES:
        tag = os.path.basename(src)[:-2]
        text = open(src).read()
        for m in re.finditer(r"^[a-z][\w *]*?\b(\w+)\(([^;{]*?)\)\n\{", text,
                             re.M):
            if re.search(r"const (?!Campaign|Mission\b|MissionUi|HubApp|"
                         r"UiState|Shell|BitJumper|Tally|Row|uint8_t|Driver)"
                         r"[\w ]+\*",
                         m.group(2)):
                got |= {"_" + m.group(1), "_%s__%s" % (m.group(1), tag)}
    return got & prog.code


def return_strings():
    """The functions that return a string, by both of their names."""
    got = set()
    for src in SOURCES:
        tag = os.path.basename(src)[:-2]
        for name in re.findall(r"^(?:static )?const char \*(\w+)\([^;{]*?\)\n\{",
                               open(src).read(), re.M):
            got |= {"_" + name, "_%s__%s" % (name, tag)}
    return got


def string_places(prog):
    """Where the functions that take strings, and no other constants, find
    them: how far up the C stack, or 255 for A and X."""
    got, returns = {}, return_strings()
    for src in SOURCES:
        tag = os.path.basename(src)[:-2]
        text = open(src).read()
        for m in re.finditer(r"^[a-z][\w *]*?\b(\w+)\(([^;{]*?)\)\n\{", text,
                             re.M):
            params = [" ".join(p.split()) for p in m.group(2).split(",")]
            if "..." in params:
                continue
            at, places = 0, []
            for i, p in enumerate(reversed(params)):
                size = (2 if "*" in p or "[" in p else
                        4 if re.search(r"\b(uint32_t|long)\b", p) else
                        1 if re.search(r"\b(u?int8_t|char)\b", p) else 2)
                if re.match(r"const char \*\w+$", p):
                    places.append(at if i else 255)
                at += size if i else 0
            others = re.search(r"const (?!char \*\w+(?:,|$)|Campaign|Mission\b|"
                               r"MissionUi|HubApp|UiState|Shell|BitJumper|"
                               r"Tally|Row|uint8_t|Driver)[\w ]+\*",
                               ", ".join(params))
            if places and not others:
                for n in ("_" + m.group(1), "_%s__%s" % (m.group(1), tag)):
                    if n in prog.code and n not in returns:
                        got[n] = places
    return got


def fonts():
    text = open("bit_jumper/pc_shell/gfx.c").read()
    rows = re.findall(r"\{ ((?:0x\w\w,){7}0x\w\w) \}", text)
    assert len(rows) == 65
    with open(OUT + "/font.inc", "w") as f:
        for r in rows:
            f.write("\t.byte " + r.replace("0x", "$") + "\n")


def write_program(prog, pages):
    u, objects = prog.u, []
    page_of = {n: i + 1 for i, (_, names) in enumerate(pages) for n in names}
    copied = check(prog, page_of)

    def out(name, text):
        path = "%s/pages/%s" % (OUT, name)
        with open(path + ".s", "w") as f:
            f.write(asmunits.HEADER + text)
        objects.append(path)

    # Who needs a stub: anything called from elsewhere.
    stubs = set()
    for n in prog.paged:
        stubs |= {r for r in prog.callees(n) if page_of[r] != page_of[n]}
    for n in prog.resident:
        stubs |= {r for r in u[n].refs if r in prog.paged_set}
        for c in prog.wants(n):
            stubs |= {r for r in u[c].refs if r in prog.paged_set}
    label = {n: "far%d" % i for i, n in enumerate(sorted(stubs))}

    for i, (at, names) in enumerate(pages):
        extra = set().union(*(prog.wants(n) for n in names))
        text = ['\t.segment "PAGE%d"\n' % (i + 1)]
        for n in sorted(names) + sorted(extra):
            text.append(u[n].text())
            if n in label:
                text.append("\t.export %s := %s\n" % (label[n], n))
        out("page%d" % (i + 1), "".join(text))

    text = ['\t.import farcall, farcall_s, farcall_t\n\t.segment "CODE"\n']
    returns = return_strings()
    for n in sorted(stubs):
        text.append("\t.export %s\n%s:\tjsr farcall%s\n\t.byte %d\n"
                    "\t.import %s\n\t.addr %s\n" %
                    (n, n, "_s" if n in returns else
                     "_t" if n in copied else "", page_of[n],
                     label[n], label[n]))
        if n in copied:
            text.append("\t.byte %s\n" % ",".join(
                str(x) for x in [len(copied[n])] + copied[n]))
    out("stubs", "".join(text))

    # The program: resident code with its constants, and all the variables.
    extra = set().union(*(prog.wants(n) for n in prog.resident - INIT))
    text = ['\t.segment "CODE"\n']
    for n in sorted((prog.resident - INIT) | {x for x in extra
                                              if u[x].kind == "code"}):
        text.append("\t.export %s\n%s" % (n, u[n].text()))
    text.append('\t.segment "INIT"\n')
    once = set().union(*(prog.wants(n) for n in INIT)) - extra
    for n in sorted(INIT | once):
        text.append("\t.export %s\n%s" % (n, u[n].text()))
    text.append('\t.segment "RODATA"\n')
    for n in sorted(extra):
        if u[n].kind == "ro":
            text.append(u[n].text())
    out("resident", "".join(text))

    room = HIGH_END - HIGH - 1110               # start.s and gfx64.s have some
    low, high, scratch, tape = [], [], [], []
    tape_room = TAPE_END - TAPE
    first = {r for n in INIT for r in u[n].refs}
    brief, most = overlay(prog)
    print("%d bytes of passing variables in %d" %
          (sum(u[n].size for n in brief), most))
    for v in sorted(prog.vars, key=lambda v: (v.name not in first, -v.size,
                                              v.name)):
        if v.name in SHARE or v.name in brief or v.name == JOB[0]:
            continue
        if v.name in SCRATCH:
            scratch.append(v)
        elif v.kind == "bss" and v.size <= room:
            high.append(v)
            room -= v.size
        elif v.kind == "bss" and v.name not in first and v.size <= tape_room:
            tape.append(v)
            tape_room -= v.size
        else:
            low.append(v)
    text = []
    for seg, some in (("HIBSS", high), ("SCRATCH", scratch),
                      ("TAPE", tape),
                      ("BSS", [v for v in low if v.kind == "bss"]),
                      ("DATA", [v for v in low if v.kind == "data"])):
        text.append('\t.segment "%s"\n' % seg)
        for v in some:
            text.append("\t.export %s\n%s" % (v.name, v.text()))
    text.append('\t.segment "BSS"\noverlay:\t.res %d\n' % most)
    text += ["\t.export %s\n%s = overlay + %d\n" % (n, n, at)
             for n, at in sorted(brief.items())]
    size = {v.name: v.size for v in prog.vars}
    for name, other in SHARE.items():
        if size[name] > size[other]:
            raise SystemExit("%s does not fit in %s" % (name, other))
        text.append("\t.export %s\n%s = %s\n" % (name, name, other))
    at, room = job_at()
    if size[JOB[0]] > room:
        raise SystemExit("%s: %d bytes do not fit in the job's %d" %
                         (JOB[0], size[JOB[0]], room))
    text.append("\t.export %s\n%s = %s + %d\n" % (JOB[0], JOB[0], JOB[1], at))
    ro = set().union(*(prog.wants(v.name) for v in low))
    text.append('\t.segment "RODATA"\n')
    text += [u[n].text() for n in sorted(ro - extra)]
    text += ["\t.export %s\n" % n for n in sorted(ro & extra)]
    out("vars", "".join(text))

    def table(name, values):
        return "\t.export %s\n%s:\t.byte %s\n" % (
            name, name, ",".join(str(v) for v in values))
    fonts()
    jobs = []
    own = ["start", "gfx64", "disk"]
    for name in own:
        run("ca65", "-I", OUT, "-o", "%s/%s.o" % (OUT, name),
            "c64_shell/%s.s" % name)
    disk = subprocess.run(["od65", "--dump-segsize", OUT + "/disk.o"],
                          capture_output=True, text=True).stdout
    if len(pages) > 255:
        raise SystemExit("%d pages, and a stub can only name 255: raise "
                         "PAGE_MAX" % len(pages))
    sizes = [256 + 8 * 256 - 1] + [prog.size(names) for _, names in pages]
    sizes[1] += int(re.search(r"PAGE1:\s+(\d+)", disk).group(1))
    sizes = [s + 1 if s % 256 == 0 else s for s in sizes]
    where, at = [], 0                           # in the REU, by 256 bytes
    for s in sizes:
        n = (s + 255) // 256
        if at // REU_WRAP != (at + n - 1) // REU_WRAP:
            at = -(-at // REU_WRAP) * REU_WRAP
        where.append(at)
        at += n
    where.append(at)
    duel = where[-1]
    chunks = -(-(duel + os.path.getsize(DUEL) // 256) // 64)
    if chunks * 64 + KEPT > REU_END:
        raise SystemExit("too much for a 1M REU: %dK of pages and art" %
                         (chunks * 16))
    out("tables", '\t.segment "RODATA"\n' +
        table("_chunk_count", [chunks]) +
        "\t.export _duel_page\n_duel_page:\t.word %d\n" % duel +
        "\t.export _dash_page\n_dash_page:\t.word %d\n" %
        (duel + (os.path.getsize(DUEL) - len(dashart.for_reu())) // 256))

    config(pages)
    for path in objects:
        jobs.append(subprocess.Popen(["ca65", "-o", path + ".o",
                                      path + ".s"]))
        if len(jobs) >= 12:
            if jobs.pop(0).wait():
                raise SystemExit("ca65 failed")
    if any([j.wait() for j in jobs]):
        raise SystemExit("ca65 failed")
    run("ld65", "-C", OUT + "/link.cfg", "-m", OUT + "/ghostwire.map",
        "-Ln", OUT + "/ghostwire.lbl", "-o", OUT + "/ghostwire.prg",
        *["%s/%s.o" % (OUT, n) for n in own], *[p + ".o" for p in objects],
        "none.lib")
    image(sizes, where, [0] + [(WINDOW + at) >> 8 for at, _ in pages])
    end = 0x801 + os.path.getsize(OUT + "/ghostwire.prg") - 2
    print("program to $%04X, %d pages, %dK of REU, and %dK of art" %
          (end, len(pages), where[-1] // 4 + 1,
           os.path.getsize(DUEL) // 1024))


def config(pages):
    with open(OUT + "/link.cfg", "w") as f:
        f.write("""SYMBOLS {
    __STACK_TOP__: type = export, value = $%04X;
}
MEMORY {
    ZP:   start = $0002, size = $007E;
    HEAD: start = $0000, size = $0002, file = %%O;
    MAIN: start = $%04X, size = $%04X, file = %%O;
    VARS: start = __INIT_RUN__, size = $%04X - __INIT_RUN__;
    HIGH: start = $%04X, size = $%04X;
    PLAY: start = $%04X, size = $%04X;
    DECK: start = $%04X, size = $%04X;
""" % (LOW_END, LOW, LOW_END - LOW - STACK, LOW_END - STACK, HIGH,
       HIGH_END - HIGH, SCRATCH_AT, SCRATCH_SIZE,
       TAPE, TAPE_END - TAPE))
        for i, (at, _) in enumerate(pages):
            f.write('    PAGE%d: start = $%04X, size = $%04X, '
                    'file = "%s/pages/%d.bin";\n' %
                    (i + 1, WINDOW + at,
                     WINDOW_END - WINDOW - at, OUT, i + 1))
        f.write("""}
SEGMENTS {
    ZEROPAGE: load = ZP, type = zp;
    LOADADDR: load = HEAD, type = ro, optional = yes;
    BASIC:    load = MAIN, type = ro;
    STARTUP:  load = MAIN, type = ro;
    LOWCODE:  load = MAIN, type = ro, optional = yes;
    ONCE:     load = MAIN, type = ro, optional = yes;
    CODE:     load = MAIN, type = ro;
    RODATA:   load = MAIN, type = ro;
    DATA:     load = MAIN, type = rw;
    INIT:     load = MAIN, type = ro, define = yes;
    BSS:      load = VARS, type = bss, define = yes;
    SCRATCH:  load = PLAY, type = bss;
    TAPE:     load = DECK, type = bss, define = yes;
    HIBSS:    load = HIGH, type = bss, define = yes;
""")
        for i in range(len(pages)):
            f.write("    PAGE%d: load = PAGE%d, type = ro;\n" % (i + 1, i + 1))
        f.write("}\n")


def image(sizes, where, homes):
    """The REU, as whole 16K files. The first bytes say whose it is, and from
    256 on is what the pager wants to know about each page, 8 bytes apiece."""
    art = open(DUEL, "rb").read()
    data = bytearray(-(-(where[-1] + len(art) // 256) // 64) * 16384)
    data[where[-1] * 256:where[-1] * 256 + len(art)] = art
    for i in range(1, len(sizes)):
        page = open("%s/pages/%d.bin" % (OUT, i), "rb").read()
        assert len(page) <= sizes[i] <= len(page) + 1, (i, len(page), sizes[i])
        data[where[i] * 256:where[i] * 256 + len(page)] = page
        data[256 + i * 8:261 + i * 8] = struct.pack("<BHH", homes[i], where[i],
                                                    sizes[i])
    # A program only starts with the pages that were built with it.
    prg = bytearray(open(OUT + "/ghostwire.prg", "rb").read())
    stamp = bytearray(8)
    for n, b in enumerate(bytes(prg) + bytes(data)):
        k = n & 7
        stamp[k] = (stamp[k] * 31 + b + 1) & 255
    mark = b"GWSTAMP!"
    at = prg.find(mark)
    assert at > 0 and prg.count(mark) == 1
    prg[at:at + 8] = stamp
    data[0:8] = stamp
    open(OUT + "/ghostwire.prg", "wb").write(prg)
    open(OUT + "/ghostwire.reu", "wb").write(data)
    for n in range(len(data) // 16384):
        with open("%s/gw%02d" % (OUT, n), "wb") as f:
            f.write(b"\x00\x80" + data[n * 16384:(n + 1) * 16384])


def make_layout(prog, trace):
    """Match the recording's functions with ours and let place.c think."""
    import numpy as np
    raw = open(trace, "rb").read()
    n = struct.unpack_from("<I", raw)[0]
    where = struct.unpack_from("<%dQ" % (n + 1), raw, 4)
    events = np.frombuffer(raw, dtype="<u2", offset=4 + 8 * (n + 1))
    exe = OUT + "/profile.exe"
    nm = subprocess.run(["nm", exe], capture_output=True, text=True).stdout
    base = [int(x.split()[0], 16) for x in nm.splitlines()
            if x.endswith(" hub_ui_init")][0]
    found = subprocess.run(
        ["addr2line", "-f", "-s", "-e", exe] +
        [hex(a - (where[0] - base)) for a in where[1:]],
        capture_output=True, text=True).stdout.split("\n")
    index = {f: i for i, f in enumerate(prog.paged)}
    number = np.full(n + 1, 65535, dtype=np.uint16)
    for i in range(n):
        f, src = found[2 * i], found[2 * i + 1].split(".")[0]
        for name in ("_%s__%s" % (f, src), "_" + f,
                     "_%s__main64" % f if src == "profile" else ""):
            if name in index:
                number[i + 1] = index[name]
                break
    ours = number[events]
    ours = ours[ours != 65535]
    keep = np.ones(len(ours), dtype=bool)
    keep[1:] = ours[1:] != ours[:-1]
    ours = ours[keep]
    ours.tofile(OUT + "/calls.bin")
    items = {}
    with open(OUT + "/functions.txt", "w") as f:
        lines = []
        for name in prog.paged:
            want = [items.setdefault(x, len(items)) for x in prog.wants(name)]
            lines.append("f %s %d %s\n" % (name, prog.u[name].size,
                                           " ".join(map(str, want))))
        for x, i in items.items():
            f.write("i %d %d\n" % (i, prog.u[x].size))
        f.writelines(lines)
    print("%d calls between %d functions" % (len(ours), len(prog.paged)))
    # A search with some luck in it: a few at once, and the best is kept.
    jobs = [subprocess.Popen(
        [os.path.abspath(OUT + "/place.exe"), OUT + "/functions.txt",
         OUT + "/calls.bin", "%s/layout%d.txt" % (OUT, seed),
         str(WINDOW_END - WINDOW), str(PAGE_MAX), str(seed)],
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        for seed in range(SEARCHES)]
    best = None
    for seed, job in enumerate(jobs):
        out, err = job.communicate()
        if job.returncode:
            raise SystemExit("place failed: " + err)
        print("search %d: %s" % (seed, err.strip().splitlines()[-1]))
        if best is None or float(out) < best[0]:
            best = (float(out), seed)
    shutil.copyfile("%s/layout%d.txt" % (OUT, best[1]), LAYOUT)


def main():
    prog = Program(compile_all())
    prog.paged_set = set(prog.paged)
    if sys.argv[1] == "layout":
        make_layout(prog, sys.argv[2])
    write_program(prog, read_layout(prog))


if __name__ == "__main__":
    main()
