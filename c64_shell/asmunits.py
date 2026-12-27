"""Take cc65's assembly apart into units, one per function or variable, so that
pager.py can put each where it likes. Only what cc65 2.19 writes is understood.
"""
import os
import re
import subprocess

TOKEN = re.compile(r"\b(?:_[A-Za-z0-9_]+|[SLM][0-9A-F]{4})\b")
# After renaming: anything global is _name, _name__file or X0000__where.
GLOBAL = re.compile(r"\b(?:_[A-Za-z0-9_]+|[SM][0-9A-F]{4}__\w+)\b")
KIND = {"CODE": "code", "RODATA": "ro", "DATA": "data", "BSS": "bss"}
STORAGE = re.compile(r"\t\.(byte|word|addr|res|dword)\b")

HEADER = """\t.setcpu "6502"
\t.smart on
\t.autoimport on
\t.case on
\t.importzp c_sp, sreg, regsave, regbank
\t.importzp tmp1, tmp2, tmp3, tmp4, ptr1, ptr2, ptr3, ptr4
\t.macpack longbranch
"""


class Unit:
    """A function, a constant or a variable. kind is code, ro, data or bss."""

    def __init__(self, name, kind, source):
        self.name, self.kind, self.source = name, kind, source
        self.lines, self.refs, self.size = [], set(), 0
        self.same_as = None

    def finish(self):
        for line in self.lines:
            self.refs.update(GLOBAL.findall(line))
        self.refs.discard(self.name)
        # A table of strings that C did not call const is still never written.
        if self.kind == "data" and self.lines and all(
                re.match(r"\t\.addr\t[SM][0-9A-F]{4}__", x)
                for x in self.lines):
            self.kind = "ro"

    def text(self):
        if self.kind == "code":
            return "\n".join(["\t.proc %s: near" % self.name] + self.lines +
                             ["\t.endproc", ""])
        if self.same_as:
            return "%s := %s\n" % (self.name, self.same_as)
        return "\n".join(["%s:" % self.name] + self.lines + [""])


def parse(path):
    """The units of one .s file."""
    tag = os.path.splitext(os.path.basename(path))[0]
    with open(path) as f:
        text = f.read().split("\n")
    exports = set(re.findall(r"^\t\.export\t+(\w+)", "\n".join(text), re.M))
    names, local = {}, {}

    # The names that belong to the file first, so that a use before the
    # definition is renamed too.
    inside = False
    for line in text:
        m = re.match(r"\.proc\t(\w+)", line)
        if line.startswith(".endproc"):
            inside = False
            continue
        if m:
            inside = True
        elif not inside:
            m = re.match(r"(\w+)(?::|\t:=)", line)
        else:
            m = None
        if m:
            name = m.group(1)
            names[name] = name if name in exports else name + "__" + tag

    def rename(line):
        return TOKEN.sub(lambda m: local.get(m.group(0)) or
                         names.get(m.group(0), m.group(0)), line)

    units, unit, proc, kind = [], None, None, "CODE"
    for i, line in enumerate(text):
        m = re.match(r'\.segment\t"(\w+)"', line)
        if m:
            kind = m.group(1)
            unit = proc if kind == "CODE" else None
            continue
        m = re.match(r"\.proc\t(\w+)", line)
        if m:
            name = names[m.group(1)]
            proc = unit = Unit(name, "code", tag)
            units.append(proc)
            # The variables inside the function: M0001 is used again in the
            # next one.
            local, k, seg = {}, i + 1, "CODE"
            while not text[k].startswith(".endproc"):
                m = re.match(r'\.segment\t"(\w+)"', text[k])
                if m:
                    seg = m.group(1)
                m = re.match(r"([SLM][0-9A-F]{4}):", text[k])
                if m and seg != "CODE":
                    local[m.group(1)] = "M%s__%s" % (m.group(1)[1:],
                                                     name.lstrip("_"))
                k += 1
            continue
        if line.startswith(".endproc"):
            proc, unit, local = None, None, {}
            continue
        if not line.strip() or line.startswith(";"):
            continue
        if kind == "CODE":
            if unit:
                unit.lines.append(rename(line))
            continue
        m = re.match(r"(\w+)\t:=\t(.*)", line)
        if m:                           # a string that is the end of another
            unit = Unit(names[m.group(1)], "ro", tag)
            unit.same_as = rename(m.group(2))
            unit.refs.update(GLOBAL.findall(unit.same_as))
            units.append(unit)
            unit = None
            continue
        m = re.match(r"(\w+):\s*(.*)", line)
        if m:
            name = local.get(m.group(1)) or names[m.group(1)]
            unit = Unit(name, KIND[kind], tag)
            units.append(unit)
            line = "\t" + m.group(2) if m.group(2) else ""
        if unit and STORAGE.match(line):
            unit.lines.append(rename(line))
    for u in units:
        u.finish()
    return units


def measure(units, work):
    """Assemble every unit in a segment of its own and read the sizes back."""
    jobs = []
    for n in range(0, len(units), 200):
        part = units[n:n + 200]
        path = "%s/size%d" % (work, n // 200)
        with open(path + ".s", "w") as f:
            f.write(HEADER)
            for k, u in enumerate(part):
                f.write('\t.segment "U%d"\n%s' % (k, u.text()))
        jobs.append((part, path, subprocess.Popen(
            ["ca65", "-o", path + ".o", path + ".s"])))
    for part, path, job in jobs:
        if job.wait():
            raise SystemExit("ca65 failed on %s.s" % path)
        out = subprocess.run(["od65", "--dump-segsize", path + ".o"],
                             capture_output=True, text=True).stdout
        got = dict(re.findall(r"^\s+U(\d+):\s+(\d+)", out, re.M))
        for k, u in enumerate(part):
            u.size = int(got.get(str(k), 0))
