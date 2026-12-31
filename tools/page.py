#!/usr/bin/env python3
"""page.py TOC.md : the contents, all parts and chapters.   page.py TOC.md map : the map of the whole.   page.py TOC.md loop 1 : the map of loop 1.
page.py TOC.md 1 [3] : chapters 1 to 3 as pages, Overview above Technical above Code above To do.
78 columns, for a code block in a terminal. TOC.md stays the source."""
import os, sys
sys.dont_write_bytecode = True; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from toc import pad, read, width, wrap

def frame(title, sections):
    print("┌" + "─" * 76 + "┐\n│ " + pad(title, 74) + " │")
    for name, lines in sections:
        print("├─ " + name + " " + "─" * (73 - width(name)) + "┤")
        for l in ["", *lines, ""]: print("│ " + pad(l, 74) + " │")
    print("└" + "─" * 76 + "┘")

def code(c):                                                                # for each topic: which file, what stands there, how it does it
    o, names = [], {t[1]: t[2] for t in c["topics"]}
    for q in c["code"]:
        left, right = f"{q['n']} {names.get(q['n'], '')}", f"{q['label']}:{q['line']}"; o += ([""] if o else []) + [pad(left, max(width(left) + 2, 74 - width(right))) + right, ""] + ["      " + l for l in q["lines"]] + [""] + ["    " + l for l in wrap(q["text"].replace("`", ""), 70)]
    return o

title, whole, parts = read(sys.argv[1]); what = sys.argv[2:]
if not what: frame(title, [(f"{p['word'].upper()} {p['n']}  {p['name']}", [*wrap(p["end"], 74), ""] + [f"  {c['n']:>2}  {c['name']}" for c in p["chapters"]]) for p in parts])
elif what[0] == "map": frame(title, [("OVERVIEW + TECHNICAL", whole)])
elif what[0] == "loop":
    for p in parts:
        if p["n"] == what[1]: frame(f"{p['word']} {p['n']}  {p['name']}", [("OVERVIEW + TECHNICAL", p["map"])])
else:
    a, b = int(what[0]), int(what[-1])
    for c in (c for p in parts for c in p["chapters"] if a <= int(c["n"]) <= b):
        o = [w for l in c["overview"] for w in wrap(l, 74)] + [""]
        for i, (x, k, t, text) in enumerate(c["topics"]):
            last = i == len(c["topics"]) - 1; o += [f"{k} {t}" + (" ✓" if x == "x" else "")] + [(" " if last else " │").ljust(5) + w for w in wrap(text, 69)] + ([] if last else [" ▼"])
        frame(f"{c['word']} {c['n']}  {c['name']}", [("OVERVIEW", o)] + ([("TECHNICAL", c["technical"])] if c["technical"] else [])
              + ([("CODE", code(c))] if c["code"] else [])
              + ([("TO DO", [("    " if j else f"[{x}] ") + w for x, t in c["todo"] for j, w in enumerate(wrap(t, 70))])] if c["todo"] else []))
