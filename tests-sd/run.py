#!/usr/bin/env python3
"""run.py [--programs FOLDER] [--break] [words ...]
Runs the real programs/sd.h, fat.h and tree.h, unchanged, on this computer against a model of the SD card controller of the
Raspberry Pi 3 and of an SD card (model.c), in virtual time. One line for each case; the exit code is 1 if one of them is wrong.
--programs FOLDER   the headers of another version of the programs
--break             damages the code in a copy, one place after another, and shows that the model sees it
words               only the cases whose name has one of them
Needs clang (or gcc 11 and up). What passes here passes in a model on a PC, not on a board."""
import concurrent.futures, os, re, shutil, struct, subprocess, sys, tempfile
here = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, here)
from fat32 import Card, Found, short

class Wrong(Exception): pass

def build(programs, there):                                 # one program: the model and the real headers
    text = {n: open(os.path.join(programs, n), encoding="utf-8").read() for n in ("pi.h", "sd.h", "fat.h", "tree.h")}
    line = "#define REG(a) (*(volatile u32 *)(u64)(a))\n"
    if text["pi.h"].count(line) != 1 or "static void to_el1" not in text["pi.h"]: raise SystemExit("pi.h is not what run.py knows: look at build()")
    to_model = "extern u32 regs[];\n#define REG(a) (*(volatile u32 *)&regs[(((a) & 0xFFF) | ((a) >> 20 == 0x3F3 ? 0x2000 : (a) >> 20 == 0x3F2 ? 0x1000 : 0)) / 4])\n"
    os.makedirs(there, exist_ok=True); open(os.path.join(there, "pi-pc.h"), "w", encoding="utf-8").write(text["pi.h"].split("static void to_el1")[0].replace(line, to_model))
    for n in ("sd.h", "fat.h", "tree.h"): open(os.path.join(there, n), "w", encoding="utf-8").write(text[n])
    says = [f for f, yes in (("-DHAS_BAD", "static int sd_bad" in text["sd.h"]), ("-DREAD_SAYS", "static int file_read" in text["fat.h"])) if yes]
    cc = os.environ.get("CC") or shutil.which("clang") or shutil.which("gcc") or sys.exit("no C compiler")
    clang = "clang" in subprocess.run([cc, "--version"], capture_output=True, text=True).stdout
    watch = ["-fsanitize=thread", *(["-mllvm", "-tsan-distinguish-volatile"] if clang else ["--param", "tsan-distinguish-volatile=1"])]          # a call before each volatile access
    o = []
    for f, more in (("board.c", [*watch, *says, "-I", there, "-Wno-unused-function"]), ("model.c", []), ("main.c", [])):
        o.append(os.path.join(there, f + ".o")); subprocess.run([cc, "-O1", "-g", "-Wall", *more, "-I", here, "-c", os.path.join(here, f), "-o", o[-1]], check=True)
    subprocess.run([cc, *o, "-o", os.path.join(there, "sd-model")], check=True); return os.path.join(there, "sd-model")

class Run:
    """one start of the board. actions: ("p", name, bytes), ("g", name), ("r", block) ..."""
    def __init__(self, sd, card, actions, *options, changes=()):
        with tempfile.TemporaryDirectory(dir=sd.work) as t:
            image, log = os.path.join(t, "card"), os.path.join(t, "log"); card.save(image, changes); args = []
            for i, a in enumerate(actions):
                f = os.path.join(t, str(i)); what = a[0]
                if what in "Ppw": open(f, "wb").write(a[2])
                args.append(what if what in "om" else f"{what}:{a[1]}:{f}" if what in "GgPprw" else ":".join(a))
            p = subprocess.run([sd.program, image, log, *options, "--", *args], capture_output=True, text=True, timeout=300)
            if p.returncode not in (0, 3): raise Wrong(f"the program ended with {p.returncode}: {p.stderr[-200:]}")
            self.actions = actions; self.out = p.stdout; self.did = []; self.rules = re.findall(r"^rule (.*)", self.out, re.M); self.hang = (re.findall(r"^hang (.*)", self.out, re.M) or [None])[0]; self.notes = re.findall(r"^note (.*)", self.out, re.M)
            for i, l in enumerate(re.findall(r"^did (.*)", self.out, re.M)):
                _, said, ms, commands, writes = [x.strip() for x in l.rsplit("|", 4)]; f = os.path.join(t, str(i))
                self.did.append({"action": actions[i], "said": said, "ms": int(ms), "writes": int(writes), "data": open(f, "rb").read() if actions[i][0] in "Ggr" and said.startswith("done") else None})
            raw = open(log, "rb").read(); self.log = [(struct.unpack_from("<I", raw, i)[0], raw[i + 4:i + 516]) for i in range(0, len(raw), 516)]
            self.cmd8 = (re.findall(r"^cmd8 (.*)", self.out, re.M) or [""])[0]
    def count(self, index): return int(re.search(rf"^seen {index} (\d+)", self.out, re.M)[1])
    def said(self, i): return self.did[i]["said"] if i < len(self.did) else "never reached"
    def told(self): return "card is bad" in self.out        # the program knows that the card is not to be trusted

START = [("o",), ("m",)]
def pattern(n, seed): return bytes((i * 7 + i // 251 + seed * 31) & 255 for i in range(n))
OTHER = pattern(1500, 1)                                    # a file that nobody touches: it has to live through everything
def usual(**kw):
    c = Card(**kw); c.file("OTHER.TXT", OTHER); c.file("NOTE.TXT", pattern(1300, 2)); c.folder("DIR"); c.file("DIR/IN.TXT", pattern(700, 3)); return c.done()

def right(r, card, want=None, told=False):                  # the bare minimum: it ends, it breaks no rule, and what it says is true
    if r.hang: raise Wrong("HANG: " + r.hang)
    if r.rules: raise Wrong("RULE: " + "; ".join(r.rules))
    f = Found(card, r.log); before = Found(card)
    if f.files.get("OTHER.TXT") != before.files.get("OTHER.TXT"): raise Wrong("LOSS: OTHER.TXT, which nobody touched, is damaged")
    if f.loss: raise Wrong("LOSS: " + "; ".join(f.loss[:2]))
    key = lambda n: n.strip("/").upper()                    # FAT does not tell "A" from "a"
    now = {key(k): v for k, v in before.files.items()}
    for d in r.did:
        a, said = d["action"], d["said"]
        if said != "done":
            if "no such file" in said and "card is bad" not in said and a[0] in "Ggxv" and key(a[1]) in now: raise Wrong(f"LIE: {key(a[1])} is there, but it says 'no such file'")
            if "card is bad" not in said: continue
            for k, v in {key(k): v for k, v in f.files.items()}.items():         # from here on it promises nothing new, but a file is the old or the new one
                if v != now.get(k) and v not in [x[2] for x in r.actions if x[0] in "Pp" and key(x[1]) == k]: raise Wrong(f"LOSS: {k} is neither the old nor the new one")
            return f
        what, name = a[0], key(a[1]) if len(a) > 1 and isinstance(a[1], str) else ""
        if what in "Gg" and d["data"] != now.get(name): raise Wrong(f"LIE: {name} is read, 'done', but these are not its bytes")
        if what in "Pp": now[name] = a[2]
        if what == "x": now.pop(name, None)
        if what == "v": now[key(a[2])] = now.pop(name, None)
        if what == "r" and d["data"] != card.blocks.get(a[1], bytes(512)): raise Wrong(f"LIE: block {a[1]} is read, but these are not its bytes")
    there = {key(k): v for k, v in f.files.items()}
    if there != now and not any(d["action"][0] == "v" for d in r.did): raise Wrong("LIE: it said " + ", ".join(repr(d["said"]) for d in r.did[2:]) + ", but the card has other bytes in " + ", ".join(sorted(k for k in {**there, **now} if there.get(k) != now.get(k))))
    return f
def tidy(f):
    if f.untidy: raise Wrong("ROOM: " + "; ".join(f.untidy))

# ---- the cases. Each gives back a text, or raises Wrong

CASES = []
def case(name): return lambda f: CASES.append((name, f)) or f

ROUND = [*START, ("G", "note.txt"), ("P", "new.txt", pattern(1100, 4)), ("P", "note.txt", pattern(600, 5)), ("G", "note.txt"), ("g", "/dir/in.txt"),
         ("p", "/DIR/A long name for a file.txt", pattern(1030, 6)), ("g", "/dir/a long name for a file.txt"), ("p", "/dir/in.txt", pattern(1600, 7)), ("x", "new.txt"), ("g", "other.txt")]
def round_trip(sd, *options, blocks=(), kind=2, **kw):
    card = usual(**kw); r = Run(sd, card, ROUND, f"kind={kind}", *options); f = right(r, card)
    if any(d["said"] != "done" for d in r.did): raise Wrong("LIE: " + "; ".join(f"{d['action'][0]} {d['action'][1:2]}: {d['said']}" for d in r.did if d["said"] != "done"))
    if r.cmd8 != ("1aa" if kind != 3 else r.cmd8): raise Wrong(f"CMD8 gave {r.cmd8}")
    tidy(f); return f"reads and writes, {r.did[0]['ms']} ms to start, {sum(d['ms'] for d in r.did) / 1000:.1f} s for all"
@case("start and files: SDHC")
def _(sd): return round_trip(sd)
@case("start and files: clusters of 4 KB")
def _(sd): return round_trip(sd, per=8, clusters=9000)
@case("start and files: a card of 32 MB, version 2, counts in bytes")
def _(sd): return round_trip(sd, kind=1)
@case("start and files: a card of version 1, no answer to CMD8")
def _(sd): return round_trip(sd, kind=3)
@case("the same, and an error leaves its line free")        # stick=0: the other possible way of the controller
def _(sd): return round_trip(sd, "stick=0", kind=3)
@case("slow card: 1 s to start and 250 ms for each write, the longest that is allowed")
def _(sd): return round_trip(sd, "init_ms=1000", "busy_us=250000", "access_us=90000")
@case("controller clock 200 MHz; the card just got its power")
def _(sd): return round_trip(sd, "base=200000000", "cold=1")
@case("the controller resets at once, and without a clock loses what comes too early")
def _(sd): return round_trip(sd, "reset_us=0", "strict_off=1")
@case("sd_on twice, with a card that needs 900 ms each time")
def _(sd):
    card = usual(); r = Run(sd, card, [*START, *START, ("g", "other.txt")], "init_ms=900"); right(r, card)
    if r.told() or r.said(4) != "done": raise Wrong("LIE: " + r.said(4) + ", but the card is right")
    return "the second start finds the card, too"
@case("files, only fat.h: both copies of the FAT, the count of free clusters")
def _(sd): card = usual(); r = Run(sd, card, [*START, ("P", "new.txt", pattern(1100, 4)), ("P", "note.txt", pattern(600, 5)), ("G", "note.txt")]); tidy(right(r, card)); return "in order"
@case("a card of 2 GB as it comes from the shop: FAT16")
def _(sd):
    card = usual(clusters=9000, per=8, kind=0x06); b = bytearray(card.blocks[card.FIRST])          # 11: 512 byte, 13: per, 17: 512 places in the root, 22: blocks of one FAT, 36: drive, 38: 0x29, then the number of the card
    struct.pack_into("<HH", b, 17, 512, 0); struct.pack_into("<H", b, 22, 64); b[36:62] = b"\x80\0\x29\x15\x0c\x1f\x5a" + b"NO NAME    " + b"FAT16   "; card.blocks[card.FIRST] = bytes(b)
    r = Run(sd, card, [*START, ("P", "new.txt", b"new")] )
    if r.hang: raise Wrong("HANG: " + r.hang)
    if r.said(1) != "no FAT32": raise Wrong(f"LIE: {r.said(1)}; a write after that changes {len(r.log)} blocks of the FAT16 card")
    return r.said(1)
@case("fat.h writes, tree.h reads: both use one block of memory for directories")
def _(sd):
    card = usual(); r = Run(sd, card, [*START, ("p", "note.txt", pattern(900, 9)), ("P", "new.txt", pattern(600, 4)), ("g", "note.txt"), ("g", "new.txt"), ("p", "note.txt", b"2"), ("x", "new.txt")]); tidy(right(r, card))
    if any(d["said"] != "done" for d in r.did): raise Wrong("LIE: " + str([d["said"] for d in r.did]))
    return "in order"
@case("the top 4 bits of an entry of the FAT stay as they are")
def _(sd):                                                  # fatgen103: they are reserved. A free entry may have some, and who writes keeps them
    card = usual(); free = range(card.free, card.free + 40); card.write_table()
    for c in free: card.table[c] = 0x50000000
    card.write_table(); r = Run(sd, card, [*START, ("P", "new.txt", pattern(1100, 4)), ("p", "two.txt", pattern(1100, 5)), ("x", "two.txt"), ("G", "new.txt")]); tidy(right(r, card)); now = Found(card, r.log).t
    if any(d["said"] != "done" for d in r.did): raise Wrong("LIE: " + str([d["said"] for d in r.did]))
    if sum(now[c] & 0x0FFFFFFF != 0 for c in free) != 3: raise Wrong("LIE: the new file does not lie where the first free entries are")
    if any(now[c] >> 28 != 5 for c in free): raise Wrong("ROOM: the reserved bits are written over")
    return "kept"
@case("a card with 1 GB of files: how long does a text of 12 KB take?")
def _(sd):
    card = Card(clusters=270000, per=8); card.file("OTHER.TXT", OTHER); card.fill(5000); card.done(); t = []
    for w in "Pp":                                          # its clusters have numbers over 65535: both halves of the first cluster count
        r = Run(sd, card, [*START, (w, "new.txt", pattern(12000, 4)), ("G", "new.txt"), ("g", "new.txt")]); right(r, card); t.append(r.did[2]["ms"] / 1000)
    return f"{t[0]:.0f} s with fat.h, {t[1]:.0f} s with tree.h (no limit is set here)"

def with_fault(sd, actions, *options, must_say=False, well=False):      # well: it has to succeed with a second try. If not, "the card is bad" is right, too
    card = usual(); r = Run(sd, card, [*START, *actions], *options); f = right(r, card)
    said = "; ".join(f"{d['action'][0]}: {d['said']}" for d in r.did[2:]) or r.did[0]["said"]
    if must_say and not r.told() and all(d["said"] == "done" for d in r.did): raise Wrong("LIE: it says 'done' for all: " + said)
    if not r.told() and any(d["said"] != "done" for d in r.did): raise Wrong("LIE: the card failed, but it says " + said)
    if well and r.told(): raise Wrong("LIE: one fault that goes away, and the card is called bad: " + said)
    return said
READ, WRITE = [("g", "other.txt")], [("p", "note.txt", pattern(1300, 9)), ("g", "note.txt")]
@case("no card")
def _(sd): return with_fault(sd, [], "kind=0", must_say=True)
@case("the card never says that it is ready")
def _(sd): return with_fault(sd, [], "init_ms=-1", must_say=True)
for i, n in ((55, "the start"), (3, "the start"), (7, "the start"), (17, "a read"), (24, "a write")):
    @case(f"one CMD{i} gets no answer, in {n}")
    def _(sd, i=i): return with_fault(sd, READ + WRITE, f"fault=silent@{i}#2x1" if i in (17, 24) else f"fault=silent@{i}#1x1", well=i in (55, 17, 24))
@case("no answer to any write command")
def _(sd): return with_fault(sd, WRITE, "fault=silent@24", must_say=True)
for ready, how in ((0, "only the error comes"), (1, "error and data come"), (2, "the error comes after the data")):
    @case(f"read, wrong checksum once, {how}")
    def _(sd, ready=ready): return with_fault(sd, READ, "fault=datacrc@17#4x1", f"crc_ready={ready}", well=True)
    @case(f"read, wrong checksum always, {how}")
    def _(sd, ready=ready): return with_fault(sd, READ, "fault=datacrc@17#4", f"crc_ready={ready}", must_say=True)
@case("read, wrong checksum always, error and data come, the line is free")
def _(sd): return with_fault(sd, READ, "fault=datacrc@17#5", "crc_ready=1", "stick=0", must_say=True)
@case("read, the data never comes")
def _(sd): return with_fault(sd, READ, "fault=nodata@17#4", must_say=True)
@case("a wrong checksum in the answer that names the card (CMD3)")
def _(sd): return with_fault(sd, READ, "fault=respcrc@3#1x1")
@case("write, wrong checksum once")
def _(sd): return with_fault(sd, WRITE, "fault=datacrc@24#2x1", well=True)
@case("write, wrong checksum once, and the card waits for CMD12")
def _(sd): return with_fault(sd, WRITE, "fault=wedge@24#2x1", well=True)
@case("write, wrong checksum always")
def _(sd): return with_fault(sd, WRITE, "fault=datacrc@24#2", must_say=True)
@case("write, the card takes the block and cannot keep it: only its status says so (CMD13)")
def _(sd): return with_fault(sd, WRITE, "fault=refused@24", must_say=True)
@case("write, the card stays busy")
def _(sd): return with_fault(sd, WRITE, "fault=busy@24#3x1", must_say=True)
@case("the card is taken out while it writes")
def _(sd): return with_fault(sd, WRITE, "fault=gone@24#3", must_say=True)
@case("a block behind the end of the card")
def _(sd):
    card = usual(); r = Run(sd, card, [("o",), ("r", card.size + 5)])
    if r.hang: raise Wrong("HANG: " + r.hang)
    if not r.told(): raise Wrong("LIE: 'done'")
    return r.said(1)

for kind, i, text in (("silent", 17, "a read command gets no answer"), ("silent", 24, "a write command gets no answer"), ("datacrc", 17, "a block comes with a wrong checksum"), ("datacrc", 24, "a block arrives with a wrong checksum"),
                      ("wedge", 24, "the same, and the card waits for CMD12"), ("busy", 24, "the card stays busy"), ("gone", 24, "the card is taken out"), ("gone", 17, "the card is taken out at a read")):
    @case(f"at each place of a session in turn: {text}")
    def _(sd, kind=kind, i=i):
        session = [("p", "note.txt", pattern(900, 9)), ("P", "new.txt", pattern(600, 4)), ("g", "note.txt")]; card = usual(); sound = Run(sd, card, [*START, *session]); n = sound.count(i)
        def one(k): return with_fault(sd, session, f"fault={kind}@{i}#{k}x1" if kind != "gone" else f"fault=gone@{i}#{k}", must_say=kind == "gone", well=kind not in ("gone", "busy"))
        with concurrent.futures.ThreadPoolExecutor(4) as pool: said = list(pool.map(one, range(1, n + 1)))
        return f"{n} places, {sum('card is bad' not in x for x in said)} went well with a second try, {sum('card is bad' in x for x in said)} said that the card is bad"

def full(sd, actions, leave, no_room):
    card = Card(); card.file("OTHER.TXT", OTHER); card.file("NOTE.TXT", pattern(1300, 2)); card.fill(leave); card.done()
    r = Run(sd, card, [*START, *actions]); f = right(r, card)
    if r.said(len(r.did) - 1) != no_room: raise Wrong(f"LIE: it says {r.did[-1]['said']!r}")
    tidy(f); return f"{r.did[-1]['said']!r} after {r.did[-1]['ms'] / 1000:.0f} s, nothing lost"
@case("full card: a new file, fat.h")
def _(sd): return full(sd, [("P", "new.txt", pattern(2500, 4))], 3, "the card is full")
@case("full card: a longer text for an old file, fat.h")
def _(sd): return full(sd, [("P", "note.txt", pattern(2500, 4))], 3, "the card is full")
@case("full card: a new file, tree.h")
def _(sd): return full(sd, [("p", "new.txt", pattern(2500, 4))], 3, "no room")
for w, h in (("P", "fat.h"), ("p", "tree.h")):
    @case(f"the text takes the last three clusters of the card, {h}")
    def _(sd, w=w): return full(sd, [(w, "new.txt", pattern(1500, 4))], 3, "done")
@case("full card: a new directory, tree.h")
def _(sd): return full(sd, [("d", "sub")], 0, "no room")
@case("full card: then rm, then there is room")
def _(sd):
    card = Card(); card.file("OTHER.TXT", OTHER); card.file("NOTE.TXT", pattern(1300, 2)); card.fill(0); card.done()
    r = Run(sd, card, [*START, ("p", "b.txt", b"b"), ("x", "note.txt"), ("p", "b.txt", b"b")]); f = right(r, card); tidy(f)
    if [r.said(i) for i in (2, 3, 4)] != ["no room", "done", "done"]: raise Wrong("LIE: " + str([d["said"] for d in r.did[2:]]))
    return "no room, done, done"
def root_full(leave):                                       # every place of the root is taken; it has one cluster of 16 places
    card = Card(); card.file("OTHER.TXT", OTHER); card.file("NOTE.TXT", pattern(1300, 2))
    for i in range(13): card.file(f"F{i}.TXT", b"x")
    card.fill(leave); return card.done()
@case("full root directory, fat.h")
def _(sd):
    card = root_full(500); r = Run(sd, card, [*START, ("P", "new.txt", pattern(1300, 4))]); f = right(r, card)
    if r.said(2) == "done": return "the directory grew"
    tidy(f); return r.said(2)
@case("full root directory, tree.h: it grows")
def _(sd):
    card = root_full(500); r = Run(sd, card, [*START, ("p", "new.txt", pattern(1300, 4)), ("g", "new.txt")]); tidy(right(r, card))
    if r.said(2) != "done": raise Wrong("LIE: " + r.said(2))
    return "done"
@case("full root directory and full card, tree.h")
def _(sd):
    card = root_full(2); r = Run(sd, card, [*START, ("p", "new.txt", pattern(1000, 4))]); tidy(right(r, card))
    if r.said(2) != "no room": raise Wrong("LIE: " + r.said(2))
    return "no room"

def circle(sd, what, actions, want):                        # what: "file": the chain of BAD.TXT goes back to its start; "root": the root's
    card = Card(); card.file("OTHER.TXT", OTHER); bad = card.file("BAD.TXT", pattern(2048, 8))
    if what == "root":
        for i in range(30): card.file(f"F{i}.TXT", b"x")
    card.done(); r = card.dirs[""]
    if what == "file": card.table[bad[2]] = bad[0]
    if what == "free": card.table[bad[1]] = 0
    if what == "out": card.table[bad[1]] = 128 * (2 * card.length + 1) + 5        # its place in the FAT would lie in the text of OTHER.TXT
    if what == "root": card.table[r[-1]] = r[0]
    card.write_table(); run = Run(sd, card, [*START, *actions])
    if run.hang: raise Wrong("HANG: " + run.hang)
    if run.rules: raise Wrong("RULE: " + "; ".join(run.rules))
    if Found(card, run.log).files.get("OTHER.TXT") != OTHER: raise Wrong("LOSS: OTHER.TXT is damaged")
    said = run.said(2)
    if said not in want: raise Wrong(f"LIE: it says {said!r}")
    return said
for what, text in (("file", "a chain that goes in a circle"), ("free", "a chain that leads into a free cluster"), ("out", "a chain that leads out of the card")):
    @case(f"{text}: read, fat.h")
    def _(sd, what=what): return circle(sd, what, [("G", "bad.txt")], ["broken chain"])
    @case(f"{text}: read, tree.h")
    def _(sd, what=what): return circle(sd, what, [("g", "bad.txt")], ["broken chain"])
    @case(f"{text}: write the file anew, fat.h")
    def _(sd, what=what): return circle(sd, what, [("P", "bad.txt", b"new")], ["done"])
    @case(f"{text}: rm, tree.h")
    def _(sd, what=what): return circle(sd, what, [("x", "bad.txt")], ["done"])
@case("the root directory goes in a circle: a name that is not there, fat.h")
def _(sd): return circle(sd, "root", [("G", "none.txt")], ["no such file", "broken chain"])
@case("the root directory goes in a circle: a name that is not there, tree.h")
def _(sd): return circle(sd, "root", [("g", "none.txt")], ["broken chain"])

# The power goes after each write. The log of all writes is done again one by one; at each place the card has to have either the
# old or the new state of the file, and everything else. Then the board starts again with that card, deletes (next_day), writes and reads
def cuts(sd, actions, may_be_two=False, next_day=()):
    card = usual(); r = Run(sd, card, [*START, *actions]); right(r, card)
    if any(d["said"] != "done" for d in r.did): raise Wrong("LIE: " + str([d["said"] for d in r.did]))
    states = [Found(card).files]; ends = [0]
    for d in r.did[2:]: ends.append(ends[-1] + d["writes"]); states.append(Found(card, r.log[:ends[-1]]).files)
    folders = [Found(card, r.log[:e]).folders for e in ends]
    def one(k):
        i = max(j for j, e in enumerate(ends[:-1]) if e <= k) if k < ends[-1] else len(ends) - 2
        f = Found(card, r.log[:k]); a, b = states[i], states[i + 1]
        two = may_be_two and any("share clusters" in t for t in f.loss)
        if f.files != a and f.files != b and not two:
            return "LOSS", f"after write {k} neither the old nor the new files: {sorted(x for x in {**a, **b, **f.files} if f.files.get(x) not in (a.get(x), b.get(x)) or x not in f.files)[:3]}"
        if f.loss and not two: return "LOSS", f"after write {k}: {f.loss[0]}"
        if f.folders not in (folders[i], folders[i + 1]) and not may_be_two: return "LOSS", f"after write {k}: folders {sorted(f.folders)}"
        again = Run(sd, card, [*START, *next_day, ("p", "later.txt", pattern(1800, 11)), ("g", "later.txt")], changes=dict(r.log[:k])); gone = {x[1].upper() for x in next_day}
        if again.hang or again.rules: return "HANG", f"after write {k}, next start: {again.hang or again.rules}"
        g = Found(card, dict(r.log[:k] + again.log)); hurt = [x for x in f.files if not any(x.upper().endswith(n) for n in gone) and g.files.get(x) != f.files[x]] or [t for t in g.loss if t not in f.loss]
        if hurt: return "LOSS", f"power cut after write {k}, then {next_day[-1][0]} {next_day[-1][1]} and a new file: {hurt[0]}"
        if again.said(len(again.did) - 1) != "done" or g.files.get("later.txt", g.files.get("LATER.TXT")) != pattern(1800, 11): return "LOSS", f"after write {k}: later.txt does not hold: {again.out[-200:]}"
        return ("ROOM", "; ".join(f.untidy)) if f.untidy else ("fine", "")
    with concurrent.futures.ThreadPoolExecutor(4) as pool: all_ = list(pool.map(one, range(len(r.log) + 1)))
    bad = [t for w, t in all_ if w in ("LOSS", "HANG")]
    if bad: raise Wrong(f"{'LOSS'}: {len(bad)} of {len(all_)} places: {bad[0]}")
    return f"{len(all_)} places: {sum(w == 'fine' for w, _ in all_)} in order, {sum(w == 'ROOM' for w, _ in all_)} with lost room or a FAT copy behind, no file damaged"
@case("power cut after each write: files, fat.h")
def _(sd): return cuts(sd, [("P", "new.txt", pattern(1100, 4)), ("P", "note.txt", pattern(1800, 5)), ("P", "note.txt", b"")], next_day=[("x", "note.txt")])
@case("power cut after each write: files, tree.h")
def _(sd): return cuts(sd, [("p", "A new file with a long name.txt", pattern(1100, 4)), ("p", "note.txt", pattern(1800, 5)), ("x", "A new file with a long name.txt"), ("p", "note.txt", b"")], next_day=[("x", "note.txt")])
@case("power cut after each write: directories that grow, tree.h")
def _(sd): return cuts(sd, [("d", "dir/A folder with quite a long name"), ("p", "dir/A folder with quite a long name/One more file with a long name, so that the folder grows.txt", b"1"), ("p", "dir/another file with a long name, also for the growing.txt", b"2"),
                           ("p", "dir/a third file with a long name, also for the growing of it.txt", b"3")], next_day=[("x", "note.txt")])
@case("power cut after each write: mv, tree.h")
def _(sd): return cuts(sd, [("v", "note.txt", "dir/a new name for it.txt")], may_be_two=True, next_day=[("x", "note.txt")])
@case("power cut after each write: mv of a directory, tree.h")
def _(sd): return cuts(sd, [("d", "sub"), ("v", "dir", "sub")], may_be_two=True, next_day=[("x", "dir/in.txt"), ("X", "dir")])

# ---- damage. (what, file, the text there, what stands there instead). A text of a version that is not there is left out; each needs one that is.
# "limits": only for the later version, whose sd.h has time limits and tries again (sd_bad)

BREAKS = [
    ("no pause between the writes to the registers", "sd.h", [("static void spaced(void) { rest(70); }", "static void spaced(void) { }")]),
    ("the bits in INTERRUPT are not written back", "sd.h", [("SD_INTERRUPT = SD_INTERRUPT;", "")]),
    ("COMMAND before ARGUMENT", "sd.h", [("ARGUMENT = argument; spaced(); COMMAND = code; spaced();", "COMMAND = code; spaced(); ARGUMENT = argument; spaced();")]),
    ("it does not wait until the clock is stable", "sd.h", [("while (!(CONTROL1 & 2)) {}", ""), ("while (!(CONTROL1 & 2) && micros() - begin < 200000) {}", "")]),
    ("the interrupt bits are not let through (SHOWN)", "sd.h", [("SHOWN = 0xFFFFFFFF;", "")]),
    ("the card clock is four times too fast", "sd.h", [("0x40 << 8 | 1 << 6", "0x50 << 8")]),
    ("the card gets no first clocks", "sd.h", [("CONTROL1 |= 4; rest(2000);", "CONTROL1 |= 4;")]),
    ("every card counts in blocks", "sd.h", [("unit = r >> 30 & 1 ? 1 : 512;", "unit = 1;")]),
    ("the WiFi chip stays on the controller", "sd.h", [("GPFSEL(3) &= ~(0x3FFFF << 12);", "")]),
    ("DATA is read before the data is there", "sd.h", [("while (!(SD_INTERRUPT & 0x20)) {}", ""), ("if (!comes(0x20)) return 0;", "")]),
    ("a write does not wait for its end, and the next command does not look", "sd.h", [("while (STATUS & 3) {}", ""), ("for (u32 begin = micros(); STATUS & 3; )", "for (u32 begin = micros(); 0; )")]),
    ("only the first copy of the FAT is written", "fat.h", [("for (u32 k = 0; k < disk.fats; k++) sd_write(held", "for (u32 k = 0; k < 1; k++) sd_write(held")]),
    ("the entry before the text (fat.h)", "fat.h", [("sd_write(at, shelf);                            // 2", "// 2"), ("do if (++c > disk.last) return 0; while (next(c));", "do if (++c > disk.last - 3) return 0; while (next(c));")]),
    ("the clusters go before the name (rm)", "tree.h", [("erase(&from.it);                                // the name first,", ""), ("give_back(first);                               // then its clusters: a cut in between loses no file", "give_back(first); erase(&from.it);")]),
    ("the old text is freed before the new entry (save)", "tree.h", [("    u64 s = to.it.slot[to.it.slots - 1];            // its short entry", "    give_back(cluster_of(&to.it.e)); u64 s = to.it.slot[to.it.slots - 1]; //")]),
    ("a cluster joins the directory before it is empty", "tree.h", [("if (!c) return 0;\n        for (u32 k = 0; k < disk.per; k++) put_block(place(c) + k, nothing_at_all);     // empty first,", "if (!c) return 0;")]),
    ("save does not give the clusters back when the card is full", "tree.h", [("if (!c) { give_back(first); return \"no room\"; }", "if (!c) return \"no room\";")]),
    ("the last cluster of the card is never used", "fat.h", [("disk.last = 1 +", "disk.last = 0 +")]),
    ("one cluster behind the end of the card", "fat.h", [("disk.last = 1 +", "disk.last = 2 +")]),
    ("the reserved bits of the FAT are written over", "fat.h", [("*e = (*e & 0xF0000000) | to;", "*e = to;")], "limits"),
    ("the high half of the first cluster is forgotten (read, fat.h)", "fat.h", [("begin = e->high << 16 | e->low;", "begin = e->low;"), ("c = e->high << 16 | e->low;", "c = e->low;")]),
    ("one try, not three", "sd.h", [("i < 3 && !sd_bad; i++) { if (read_once", "i < 1 && !sd_bad; i++) { if (read_once"), ("i < 3 && !sd_bad; i++) { if (write_once", "i < 1 && !sd_bad; i++) { if (write_once")], "limits"),
    ("no CMD12 after an error", "sd.h", [("command(0x0CC30000, 0);", "")], "limits"),
    ("only the half for commands is reset after an error", "sd.h", [("half <= 1 << 26", "half <= 1 << 25")], "limits"),
    ("a read that failed gives zeros and says nothing", "sd.h", [("sd_bad = 1;\n    for (int i = 0; i < 128", "for (int i = 0; i < 128")], "limits"),
    ("a write that failed says nothing", "sd.h", [("if (write_once(block, from)) return; stop(); }\n    sd_bad = 1;", "if (write_once(block, from)) return; stop(); }")], "limits"),
    ("the checksum of a read is not looked at", "sd.h", [("return comes(2);                                // and", "for (u32 b = micros(); STATUS & 2 && micros() - b < 1000; ) {} return 1; // and")], "limits"),
]

class Sd:
    def __init__(self, programs, work): self.work = work; self.program = build(programs, work)
def judge(sd, wanted, show=True):
    said = {}
    for name, f in CASES:
        if wanted and not any(w.lower() in name.lower() for w in wanted): continue
        try: text, ok = f(sd), True
        except Wrong as e: text, ok = str(e), False
        except subprocess.TimeoutExpired: text, ok = "HANG: 300 seconds of this computer", False
        said[name] = ok, text
        if show: print(f"{'ok   ' if ok else 'WRONG'} {name:<76} {text}", flush=True)
    return said

def main(args):
    programs = os.path.join(here, "..", "programs")
    if "--programs" in args: i = args.index("--programs"); programs = args[i + 1]; del args[i:i + 2]
    damage = "--break" in args; wanted = [a for a in args if not a.startswith("--")]
    with tempfile.TemporaryDirectory(prefix="egg-sd-") as top:
        sound = judge(Sd(programs, os.path.join(top, "sound")), [] if damage else wanted, not damage)
        if not sound: sys.exit("no such case")
        if not damage: print(f"{sum(ok for ok, _ in sound.values())} of {len(sound)} right, in the model on a PC"); return any(not ok for ok, _ in sound.values())
        blind = 0; good = [n for n, (ok, _) in sound.items() if ok]
        for n, (what, file, changes, *only) in enumerate(BREAKS):
            if wanted and not any(w.lower() in what.lower() for w in wanted): continue
            if only and "static int sd_bad" not in open(os.path.join(programs, "sd.h"), encoding="utf-8").read(): print(f"left  {what:<76} this sd.h has no time limits"); continue
            copy = os.path.join(top, f"b{n}"); shutil.copytree(programs, os.path.join(copy, "programs"), ignore=lambda d, names: [x for x in names if not x.endswith(".h")])
            p = os.path.join(copy, "programs", file); s = open(p, encoding="utf-8").read(); done = 0
            for a, b in changes:
                if s.count(a) == 1: s = s.replace(a, b); done += 1
            open(p, "w", encoding="utf-8").write(s)
            if not done: print(f"WRONG {what:<76} the text to change is not in {file} any more"); blind += 1; continue
            now = judge(Sd(os.path.join(copy, "programs"), os.path.join(copy, "work")), good, False); seen = [(k, t) for k, (ok, t) in now.items() if not ok]
            blind += not seen; print(f"{'seen ' if seen else 'BLIND'} {what:<76} {len(seen)} of {len(good)} cases: {seen[0][0]}: {seen[0][1][:150]}" if seen else f"BLIND {what}", flush=True)
        return blind > 0
if __name__ == "__main__": sys.exit(main(sys.argv[1:]))
