#!/usr/bin/env python3
"""check.py TOC.md [--fix] : numbers in order, content behind every topic, to-dos, and diagrams whose lines really meet and run from top to bottom.
And code that stands in the file it names. --fix writes the right line numbers into TOC.md, when a file has moved on."""
import os, re, sys
sys.dont_write_bytecode = True; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from toc import read, spots, where, width
ARM = {"│": "ud", "─": "lr", "┌": "dr", "┐": "dl", "└": "ur", "┘": "ul", "├": "udr", "┤": "udl", "┬": "dlr", "┴": "ulr", "┼": "udlr"}
STEP = {"u": (-1, 0, "d", "▲"), "d": (1, 0, "u", "▼"), "l": (0, -1, "r", "◄"), "r": (0, 1, "l", "►")}
bad = []

def cells(line):                                                    # one entry for each column: a letter with its marks
    out = []
    for c in line:
        if width(c): out.append(c)
        elif out: out[-1] += c
    return out

def lines_meet(where, text):
    g = [cells(l) for l in text]; at = lambda y, x: g[y][x][0] if 0 <= y < len(g) and 0 <= x < len(g[y]) else " "
    for y, row in enumerate(g):
        for x, c in enumerate(row):
            for a in ARM.get(c, ""):
                dy, dx, back, head = STEP[a]; n = at(y + dy, x + dx)
                if n in ARM: ok = back in ARM[n]
                elif n in "▲▼◄►": ok = True
                elif dy: ok = any(at(y + dy, x + k) != " " for k in (-1, 0, 1))        # a label above or below the line
                else: ok = n != " " or at(y, x + 2 * dx) != " "                          # a label beside it, one space away
                if not ok: bad.append(f"{where}, line {y + 1}, column {x + 1}: {c} ends in nothing")
            if "u" in ARM.get(c, "") and at(y - 1, x) not in " ▲▼◄►" and at(y - 1, x) not in ARM:
                l = r = x
                while at(y - 1, l - 1) != " " or at(y - 1, l - 2) != " ": l -= 1
                while at(y - 1, r + 1) != " " or at(y - 1, r + 2) != " ": r += 1
                into = [k for k in range(l, r + 1) if at(y - 2, k) == "▼" or "d" in ARM.get(at(y - 2, k), "")]
                if into and x not in into: bad.append(f"{where}, line {y + 1}, column {x + 1}: {c} is beside the line that comes in above, column {into[0] + 1}")
            if c in "▲▼◄►":
                a = {"▼": "u", "▲": "d", "►": "l", "◄": "r"}[c]; dy, dx, back, _ = STEP[a]; n = at(y + dy, x + dx)
                if back not in ARM.get(n, ""): bad.append(f"{where}, line {y + 1}, column {x + 1}: {c} without a line")
    for y, l in enumerate(text):
        if width(l) > 74: bad.append(f"{where}, line {y + 1}: {width(l)} columns, 74 fit")
        if "→" in l: bad.append(f"{where}, line {y + 1}: a chain on one line; the flow runs from top to bottom")

_, whole, parts = read(sys.argv[1]); s = open(sys.argv[1], encoding="utf-8").read(); chapters = [c for p in parts for c in p["chapters"]]
def has_all(where, map_, cs):
    lines_meet(where, map_); bad.extend(f"{where}: {c['word']} {c['n']} is missing" for c in cs if not re.search(rf"(?<!\d){c['n']}\s+{re.escape(c['name'].split()[0])}", "\n".join(map_)))
if re.search(r"prerequisite", s, re.I): bad.append("prerequisites")
if whole: has_all("the map of the whole", whole, chapters)
for i, p in enumerate(parts, 1):
    w = f"{p['word']} {i}"
    if p["n"] != str(i): bad.append(f"{w}: number")
    if p["map"]: has_all(f"map of {w}", p["map"], p["chapters"])
    elif not whole: bad.append(f"{w}: no map")
for i, c in enumerate(chapters, 1):
    k = [t[1] for t in c["topics"]]; w = f"{c['word']} {i}"
    if c["n"] != str(i): bad.append(f"{w}: number")
    if not c["overview"]: bad.append(f"{w}: no overview")
    if k != [f"{i}.{j}" for j in range(1, len(k) + 1)] or not 2 <= len(k) <= 5: bad.append(f"{w}: topics {k}")
    if not 1 <= len(c["todo"]) <= 3: bad.append(f"{w}: {len(c['todo'])} to-dos")
    if c["technical"]:
        lines_meet(w, c["technical"]); bad += [f"{w}: {t} is not in the diagram" for t in k if t + " " not in "\n".join(c["technical"]) + " "]
moved = []
for c in chapters:
    k = {t[1] for t in c["topics"]}
    for q in c["code"]:
        w = f"{c['word']} {c['n']}, code of {q['n']}"
        if q["n"] not in k: bad.append(f"{w}: no such topic")
        if not q["text"]: bad.append(f"{w}: no words about how it does it")
        bad += [f"{w}: {width(l)} columns, 66 fit: {l[:40]}" for l in q["lines"] if width(l) > 66]
        bad += [f"{w}: `{t}` is not in the lines above it" for t in q["text"].split("`")[1::2] if not any(spots(t, l) for l in q["lines"])]
        if not os.path.exists(q["path"]): bad.append(f"{w}: no file {q['path']}"); continue
        n = where(q["path"], q["lines"])
        if n is None: bad.append(f"{w}: {q['label']} does not say this: {q['lines'][0][:50]}")
        elif n != q["line"]: moved.append((q, n))
if moved and "--fix" in sys.argv:
    for q, n in moved: s = re.sub(rf"^(- {re.escape(q['n'])} \[{re.escape(q['label'])}:){q['line']}(\]\(\S+?#L){q['line']}\)", rf"\g<1>{n}\g<2>{n})", s, count=1, flags=re.M)
    open(sys.argv[1], "w", encoding="utf-8").write(s); print(f"{len(moved)} line numbers written")
else: bad += [f"code of {q['n']}: {q['label']}:{q['line']} is line {n} now (--fix writes it)" for q, n in moved]
none = [c["n"] for c in chapters if not c["technical"]]; pieces = sum(len(c["code"]) for c in chapters)
print(f"{len(parts)} parts, {len(chapters)} chapters, {sum(len(c['topics']) for c in chapters)} topics, {sum(len(c['todo']) for c in chapters)} to-dos, {len(chapters) - len(none)} technical diagrams, {pieces} pieces of code"
      + (f" (none yet: {' '.join(none)})" if none else "")); print("\n".join(bad) or "ok"); sys.exit(bool(bad))
