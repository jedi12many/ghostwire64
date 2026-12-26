"""Finds code or data in one overlay that another overlay points at.

Only one overlay is in memory at a time, and the linker does not mind a
reference into one that is not. It builds, and reads whatever is there. This
reads the linker's debug file and lists every such reference.

    python check_overlays.py ghostwire.dbg
"""
import re
import sys

# Resident code that calls into an overlay it has just loaded.
ALLOWED = {
    ("CODE", "_end_run"), ("CODE", "_hub_run"),
    ("CODE", "_job_run"), ("CODE", "_deck_run"),
}


def records(path):
    for text in open(path, encoding="latin-1"):
        kind, _, rest = text.rstrip("\n").partition("\t")
        yield kind, dict(re.findall(r'(\w+)=("[^"]*"|[^,]*)', rest))


def main(path):
    seg, span, line, sym = {}, {}, {}, {}
    for kind, f in records(path):
        if kind == "seg":
            seg[f["id"]] = f["name"].strip('"')
        elif kind == "span":
            span[f["id"]] = seg.get(f["seg"])
        elif kind == "line":
            line[f["id"]] = f.get("span", "").split("+")
        elif kind == "sym":
            sym[f["id"]] = f

    found = set()
    for s in sym.values():
        # An import points at the symbol that was exported.
        home = sym.get(s.get("exp"), s)
        where = seg.get(home.get("seg"), "")
        if not where.startswith("OVERLAY"):
            continue
        name = home["name"].strip('"')
        # A table of strings, "static const char *names[]", sits in resident
        # memory and points at strings in its own file's overlay. That is
        # safe while only that overlay's code reads the table.
        literal = re.match(r"S[0-9A-F]{4}$", name)
        for ref in filter(None, s.get("ref", "").split("+")):
            for part in filter(None, line.get(ref, [])):
                user = span.get(part)
                if literal and user == "DATA":
                    continue
                if user and user != where and (user, name) not in ALLOWED:
                    found.add((user, where, name))

    for user, where, name in sorted(found):
        print("%s uses %s, which is in %s" % (user, name, where))
    print("%d reference(s) across overlays" % len(found))
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
