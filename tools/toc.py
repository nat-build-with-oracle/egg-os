"""What page.py and check.py share: reading a contents file (form: SKILL.md) and the width of a text in a terminal."""
import os, re, unicodedata as u

PART, CHAPTER = "Loop|ช่วงที่", "บทที่|ขั้นที่"                                    # a course has loops and chapters, a walk through one thing has stretches and steps

def width(s): return sum(u.category(c) not in ("Mn", "Me") for c in s)      # Thai marks above and below take no column
def pad(s, n): return s + " " * (n - width(s))

def wrap(s, n):                                                             # breaks at spaces only, never inside a Thai word
    out = [""]
    for w in s.split(" "):
        if out[-1] and width(out[-1]) + 1 + width(w) > n: out.append(w)
        else: out[-1] = (out[-1] + " " + w).strip()
    return out

def fence(s):
    m = re.search(r"^```\n(.*?)^```$", s, re.M | re.S); return m[1].rstrip("\n").split("\n") if m else []

CODE = re.compile(r"^- (\d+\.\d+) \[([^\]]+?):(\d+)\]\((\S+?)#L\d+\)\n\n  ```\w*\n(.*?)\n  ```\n\n(.*?)(?=^- \d+\.\d+ \[|\Z)", re.M | re.S)
def codes(s, folder):                                                       # what a chapter shows of the real code: which topic, which file and line, the lines, and how they do it
    return [dict(n=m[1], label=m[2], line=int(m[3]), path=os.path.normpath(os.path.join(folder, m[4])), lines=[l[2:] for l in m[5].split("\n")], text=" ".join(m[6].split())) for m in CODE.finditer(s)]

def spots(term, line):                                                      # where the words' `term` stands in a line of code: as a whole, not inside another name or number, and however wide the spaces are
    r = r"\s+".join(map(re.escape, term.split())); r = (r"(?<!\w)" if re.match(r"\w", term) else "") + r + (r"(?!\w)" if re.search(r"\w$", term) else "")
    return [m.span() for m in re.finditer(r, line)] if term.strip() else []

def where(path, lines):
    """The line of the file where this piece of code begins, or None if the file does not say that. White space does not count, "…" stands for what was left out, comments may be missing."""
    raw = open(path, encoding="utf-8").read().split("\n")
    if path.endswith(".patch"): raw = [l[1:] if l[:1] in "+ " else "" for l in raw]
    for bare in (False, True):
        flat, at = [], []
        for k, l in enumerate(raw, 1):
            if bare: l = re.sub(r"(^|\s)(//|#(?=\s)).*$|/\*.*?\*/", "", l)
            for c in l:
                if not c.isspace(): flat.append(c); at.append(k)
        flat = "".join(flat); parts = [q for q in "".join("".join(lines).split()).split("…") if q]; best = None; i = flat.find(parts[0])
        while i >= 0:
            end = i + len(parts[0])
            for q in parts[1:]:
                end = flat.find(q, end)
                if end < 0: break
                end += len(q)
            if end > 0 and (best is None or end - i < best[0]): best = (end - i, at[i])
            i = flat.find(parts[0], i + 1)
        if best: return best[1]

def read(path):
    """(title, map of the whole or [], parts); part = dict(word, n, name, end, map, chapters), chapter = dict(word, n, name, overview, topics, technical, todo)"""
    s = open(path, encoding="utf-8").read(); head, *rest = re.split(rf"^## ({PART}) ", s, flags=re.M); parts = []
    for word, body in zip(rest[::2], rest[1::2]):
        top, *more = re.split(rf"^### ({CHAPTER}) ", body, flags=re.M); n, name = top.split("\n")[0].split(" ", 1); cs = []
        for cword, c in zip(more[::2], more[1::2]):
            first, text = c.split("\n", 1); k, title = first.split(" ", 1); sec = dict(re.findall(r"^\*\*(Overview|Technical|Code|To do)\*\*\n(.*?)(?=^\*\*(?:Overview|Technical|Code|To do)\*\*$|\Z)", text, re.M | re.S)); o = sec.get("Overview", "")
            cs.append(dict(word=cword, n=k, name=title, overview=[l.strip() for l in o.split("\n") if l.strip() and not l.startswith("- [")], topics=re.findall(r"^- \[([ x])\] (\S+) (.+?): (.+)$", o, re.M),
                           technical=fence(sec.get("Technical", "")), code=codes(sec.get("Code", ""), os.path.dirname(os.path.abspath(path))), todo=re.findall(r"^- \[([ x])\] (.+)$", sec.get("To do", ""), re.M)))
        parts.append(dict(word=word, n=n, name=name, end=next((l.strip() for l in top.split("\n")[1:] if l.strip() and not l.startswith("```")), ""), map=fence(top), chapters=cs))
    return re.search(r"^# (.+)$", head, re.M)[1], fence(head), parts
