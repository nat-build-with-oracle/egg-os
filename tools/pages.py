#!/usr/bin/env python3
"""pages.py                 writes course/: one page for each chapter of COURSE.md with its lesson from course/lessons/, and the contents, course/README.md
pages.py --check         says whether these pages are still what COURSE.md says
pages.py --wiki FOLDER   the same as pages of a GitHub wiki, with a sidebar
COURSE.md and course/lessons/ are the source. Change those, then run this."""
import os, re, sys
sys.dont_write_bytecode = True; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from toc import read

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); name, _, loops = read(os.path.join(root, "COURSE.md")); source = open(os.path.join(root, "COURSE.md"), encoding="utf-8").read()
REPO = "https://github.com/nat-build-with-oracle/egg-os"; wiki = "--wiki" in sys.argv; every = [(p, c) for p in loops for c in p["chapters"]]
RUNS = {int(m[1]): m[0] for f in sorted(os.listdir(os.path.join(root, "programs")), reverse=True) if (m := re.match(r"(\d\d)-[a-z0-9]+\.[cS]$", f)) and f != "13-works.c"}

def slug(c): return f"{int(c['n']):02d}-" + re.sub(r"[^\w]+", "-", c["name"]).strip("-").lower()
def link(c, words): return f"[{words}]({slug(c)}{'' if wiki else '.md'})"
def file(path): return f"{REPO}/blob/main/{path}" if wiki else "../" + path
def picture(f, words): return f"![{words}]({REPO}/raw/main/course/pictures/{f})" if wiki else f"![{words}](pictures/{f})"
def large(f, words, big):  # a small picture; a click opens the large one
    return f"[{picture(f, words)}]({REPO}/raw/main/course/pictures/large/{big}.png)"
def strip(k, words): return [large(f"{k}-strip.jpg", words, k), ""] if os.path.exists(os.path.join(root, "course", "pictures", f"{k}-strip.jpg")) else []
def language(path): return {"c": "c", "h": "c", "S": "asm", "inc": "asm", "py": "python"}.get(path.rsplit(".", 1)[-1], "")

def page(i):
    p, c = every[i]; k = int(c["n"]); names = {t[1]: t[2] for t in c["topics"]}; before, after = (every[i - 1][1] if i else None), (every[i + 1][1] if i + 1 < len(every) else None)
    way = " · ".join(filter(None, [before and link(before, f"← {before['n']} {before['name']}"), f"[สารบัญ]({'Home' if wiki else 'README.md'})", after and link(after, f"{after['n']} {after['name']} →")])); out = [f"# บทที่ {c['n']} {c['name']}", "", f"Loop {p['n']} {p['name']} · {way}", ""]
    out += strip(slug(c), f"บทที่ {c['n']} {c['name']} ทั้งบทในภาพเดียว") + ["<sub>กดที่ภาพเพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>", ""]
    for part, words in (("1-overview", "Overview และผัง"), ("2-code", "โค้ดจริงของแต่ละหัวข้อ")):
        f = f"{slug(c)}-{part}.png"
        if os.path.exists(os.path.join(root, "course", "pictures", f)): out += [large(f, f"บทที่ {c['n']} {c['name']}: {words}", slug(c)), ""]
    out += ["## Overview", "", "  \n".join(c["overview"]), "", *(f"- **{n} {t}**: {words}" for _, n, t, words in c["topics"]), "", "## Technical", "", "```", *c["technical"], "```", ""]
    lesson = os.path.join(root, "course", "lessons", f"{k:02d}.md")
    if os.path.exists(lesson): out += ["## บทเรียน", "", open(lesson, encoding="utf-8").read().strip(), ""]
    if c["code"]:
        out += ["## Code", ""]
        for q in c["code"]: path = os.path.relpath(q["path"], root); out += [f"### {q['n']} {names.get(q['n'], '')}", "", f"[{path}:{q['line']}]({file(path)}#L{q['line']})", "", "```" + language(path), *q["lines"], "```", "", q["text"], ""]
    if k in RUNS: out += ["## รันดู", "", "```", f"just prove {k}          # build แล้วทดสอบในเครื่องจำลอง", f"just {'screen' if k in (4, 5, 7, 10) else 'run'} {k}".ljust(20) + ("# เปิดจอเป็นหน้าต่าง พิมพ์ใน Terminal" if k in (4, 5, 7, 10) else "# เห็นผลใน Terminal หยุดด้วย Ctrl-A แล้ว X"), "```", ""]
    out += ["## To do", "", *(f"- [{x}] {t}" for x, t in c["todo"]), "", "---", "", way, ""]
    return "\n".join(out) + (f"\n<sub>หน้านี้สร้างจาก [COURSE.md]({file('COURSE.md')}) และ [course/lessons]({REPO}/tree/main/course/lessons) แก้ที่นั่นครับ</sub>\n")
def contents():
    out = [f"# {name}", "", f"[![หลักสูตรทั้ง 20 บทในภาพเดียว]({REPO + '/raw/main/pictures/course.jpg' if wiki else '../pictures/course.jpg'})]({REPO}/raw/main/course/pictures/large/course.png)", "", "<sub>กดที่ภาพไหนก็ได้ในหน้านี้เพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>", "", "Raspberry Pi 3 A+ · AArch64 · C และ assembly", "", "> **ยังไม่เสร็จครับ** บทที่ 1 ถึง 19 มีบทเรียน ผัง และโค้ดที่รันได้ในเครื่องจำลอง บทที่ 20 Network ยังไม่มีโค้ดและบทเรียน ระบบก่อนหน้านี้ของเรารันบนบอร์ดจริงแล้ว แต่โปรแกรมของบทเรียนยังไม่ได้ลองบนบอร์ด อยากช่วยเขียนหรือช่วยตรวจ ดูที่ " + (f"[CONTRIBUTING]({REPO}/blob/main/CONTRIBUTING.md)" if wiki else "[CONTRIBUTING](../CONTRIBUTING.md)"), ""]
    for p in loops: out += [f"## Loop {p['n']} {p['name']}", "", p["end"], "", "| บท | เนื้อหา |", "|---|---|", *(f"| {link(c, c['n'] + ' ' + c['name'])} | {', '.join(t[2] for t in c['topics'])} |" for c in p["chapters"]), "", "```", *p["map"], "```", ""] + strip(f"loop-{p['n']}", f"Loop {p['n']} {p['name']}") + [x for c in p["chapters"] for x in [f"**{link(c, 'บทที่ ' + c['n'] + ' ' + c['name'])}**", "", *strip(slug(c), f"บทที่ {c['n']} {c['name']}")]]
    return "\n".join(out)

files = {("Home" if wiki else "README") + ".md": contents(), **{slug(c) + ".md": page(i) for i, (_, c) in enumerate(every)}}
if wiki: files["_Sidebar.md"] = "\n".join(["**[Egg OS](Home)**", ""] + [l for p in loops for l in [f"**Loop {p['n']}** {p['name']}", "", *(f"- {link(c, c['n'] + ' ' + c['name'])}" for c in p["chapters"]), ""]] + [f"[โค้ด]({REPO})"]) + "\n"
to = sys.argv[sys.argv.index("--wiki") + 1] if wiki else os.path.join(root, "course"); os.makedirs(to, exist_ok=True); old = [f for f, text in files.items() if not os.path.exists(os.path.join(to, f)) or open(os.path.join(to, f), encoding="utf-8").read() != text]
if "--check" in sys.argv: print("\n".join(f"course/{f} is not what COURSE.md says: run tools/pages.py" for f in old) or "pages: ok"); sys.exit(bool(old))
for f, text in files.items(): open(os.path.join(to, f), "w", encoding="utf-8").write(text)
print(f"{len(files)} pages in {to}, {len(old)} new or changed")
