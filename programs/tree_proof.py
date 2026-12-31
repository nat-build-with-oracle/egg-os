"""The proof of 10-tree (pi.py calls it). Three cards made with pi.py's own functions:
1. files and folders that the computer wrote, changed by the kernel; then the computer's fsck and the computer's reading of every name and byte
2. a card damaged on purpose: a chain in a circle, one that is cut, a directory that leads into itself, a name that begins with 0x05
3. every write of the kernel is logged by QEMU and done again one by one: what would be on the card if the power went after that write"""
import codecs, os, shutil, struct, subprocess, tempfile

pc = None                                                   # pi.py itself

def fill(card, dirs, files, gone=()):                       # the computer writes (and deletes) on the card
    if pc.MAC:
        with pc.attached(card) as disk:
            top = pc.volume(disk)
            for d in dirs: os.makedirs(os.path.join(top, d))
            for n, data in [*files.items(), *((n, b"deleted") for n in gone)]:
                with open(os.path.join(top, n), "wb") as f: f.write(data)
            for n in gone: os.remove(os.path.join(top, n))
            hidden = [os.path.join(folder, n) for folder, _, names in os.walk(top) for n in names if n.startswith("._")]
            for p in hidden:                                # macOS may keep notes of its own beside a file, as "._name": a directory with one is not empty
                if os.path.exists(p): os.remove(p)
    else:
        image = card + "@@1M"
        os.environ["LC_ALL"] = "C.UTF-8"; made = set()       # mtools writes a Thai name rightly only in a UTF-8 locale
        for d in dirs:                                      # and it makes no parents by itself
            for k in range(d.count("/") + 1):
                p = "/".join(d.split("/")[:k + 1])
                if p not in made: made.add(p); pc.sh(pc.tool("mmd"), "-i", image, "::" + p)
        for n, data in [*files.items(), *((n, b"deleted") for n in gone)]: subprocess.run([pc.tool("mcopy"), "-o", "-i", image, "-", "::" + n], input=data, check=True)
        for n in gone: pc.sh(pc.tool("mdel"), "-i", image, "::" + n)
    return card

def walk_tree(top):                                         # {path: bytes, or None for a directory}
    found = {}
    for folder, dirs, files in os.walk(top):
        dirs[:] = [d for d in dirs if d not in (".fseventsd", ".Trashes", ".Spotlight-V100")]
        for n in dirs + files:
            if n.startswith("._") or n in (".fseventsd", ".Trashes", ".Spotlight-V100"): continue      # what macOS keeps for itself
            p = os.path.join(folder, n); found[os.path.relpath(p, top)] = None if n in dirs else open(p, "rb").read()
    return found
def judge(card):                                            # (is the file system in order, everything on it), said by the computer
    if pc.MAC:
        with pc.attached(card, "noMount") as disk: check = subprocess.run(["fsck_msdos", "-n", disk.replace("/dev/", "/dev/r") + "s1"], capture_output=True, text=True)
        with pc.attached(card, "readOnly") as disk: return check.returncode == 0, walk_tree(pc.volume(disk))
    part = card + ".part"
    with open(card, "rb") as a, open(part, "wb") as b: a.seek(1 << 20); shutil.copyfileobj(a, b, 1 << 24)
    check = subprocess.run([pc.tool("fsck.vfat"), "-n", part], capture_output=True, text=True); os.unlink(part)
    with tempfile.TemporaryDirectory() as out:
        pc.sh(pc.tool("mcopy"), "-s", "-n", "-i", card + "@@1M", "::*", out); return check.returncode == 0, walk_tree(out)

# ---- a second reader of FAT32, for card 2 (to damage it) and card 3 (to look at a card in the middle of a change, many times)

def le(b): return int.from_bytes(b, "little")
class Fat:
    def __init__(self, f):
        self.f = f; first = le(self.read(0)[454:458]); b = self.read(first)
        self.per, self.fat, length, self.root = b[13], first + le(b[14:16]), le(b[36:40]), le(b[44:48]); self.data = self.fat + b[16] * length; self.copies, self.length = b[16], length
        self.table = self.read(self.fat, length); self.odd = []   # odd: directories whose "." or ".." is wrong
    def read(self, block, n=1): self.f.seek(block * 512); return self.f.read(n * 512)
    def chain(self, c):
        seen = []
        while 2 <= c < 0x0FFFFFF8 and c not in seen: seen.append(c); c = le(self.table[4 * c:4 * c + 4]) & 0x0FFFFFFF
        return seen
    def bytes(self, c): return b"".join(self.read(self.data + (c - 2) * self.per, self.per) for c in self.chain(c))
    def entries(self, cluster):                             # (name, the 11 bytes, the entry, where it lies in the image)
        raw = self.bytes(cluster); where = [(self.data + (c - 2) * self.per) * 512 + i for c in self.chain(cluster) for i in range(0, self.per * 512, 32)]; parts = {}
        for i in range(0, len(raw), 32):
            e = raw[i:i + 32]
            if not e[0]: return
            if e[0] == 0xE5: parts = {}; continue
            if e[11] & 0x3F == 0x0F:
                if e[0] & 0x40: parts = {}
                parts[e[0] & 0x1F] = (e[13], e[1:11] + e[14:26] + e[28:32]); continue
            if e[11] & 8: parts = {}; continue
            s = 0
            for c in e[:11]: s = ((s >> 1 | s << 7) + c) & 255
            if parts and sorted(parts) == list(range(1, len(parts) + 1)) and all(p[0] == s for p in parts.values()):
                name = b"".join(parts[n][1] for n in sorted(parts)).decode("utf-16le", "replace").split("\0")[0]
            else:
                base, ext = e[:8].rstrip().decode("latin1"), e[8:11].rstrip().decode("latin1")
                name = (base.lower() if e[12] & 8 else base) + ("." + (ext.lower() if e[12] & 16 else ext) if ext else "")
            parts = {}; yield name, e[:11], e, where[i // 32]
    def tree(self, cluster=None, path="", deep=0):          # as walk_tree, and it looks at what a directory needs
        cluster = cluster or self.root; found = {}; briefs = set()
        for name, brief, e, _ in self.entries(cluster):
            if brief in (b".          ", b"..         "): continue
            assert brief not in briefs, f"two entries {brief} in /{path}"; briefs.add(brief)
            first = le(e[20:22]) << 16 | le(e[26:28])
            if e[11] & 16:
                dots = self.bytes(first)[:64]; up = le(dots[52:54]) << 16 | le(dots[58:60])
                if not (dots[:11] == b".          " and dots[32:43] == b"..         " and up == (0 if cluster == self.root else cluster)): self.odd.append(path + name)
                assert deep < 8; found[path + name] = None; found.update(self.tree(first, path + name + "/", deep + 1))
            else: found[path + name] = self.bytes(first)[:le(e[28:32])]
        return found

# ---- the sessions

def told(pi, line):                                         # type one command; what it answered, on the serial line
    pi.types(line + "\r"); return "\n" + pi.hears("> ", 90).removesuffix("> ").rstrip("\n")
def session(pi, steps, wrong):                              # steps: (command, what its answer has to contain or a test of it)
    for line, want in steps:
        got = told(pi, line)
        ok = want(got) if callable(want) else got == ("\n" + want if want else "\n")
        if not ok: wrong.append(f"{line[:40]!r} answered {got[-120:]!r}")
def has(*words): return lambda got: all(w in got.replace("\n", "") for w in words)

def connect(name, base, card):
    class Typing(pc.Pi):
        def says(self, seconds=1.0):                        # a Thai letter is 3 byte, and they may not arrive together
            pc.time.sleep(seconds); s, self.left = self.left + self.utf8.decode(self.p.stdout.read() or b""), ""; return s
        utf8 = None
    pi = Typing.__new__(Typing); pi.utf8 = codecs.getincrementaldecoder("utf-8")("replace"); pi.__init__(name, base, card); pi.hears("> ", 60); return pi

LONG255 = "m" * 251 + ".txt"
def card_one(base, card):
    pc.make_card(card, {"HELLO.TXT": b"hello from outside\n", "LONG.TXT": pc.LONG})
    before = {"Notes From The Mac/a long file name made by the computer.txt": b"long name, from the computer\n",
              "Notes From The Mac/deeper/bottom.txt": b"the bottom\n", "บันทึก/วันนี้.txt": "วันนี้จากคอมพิวเตอร์\n".encode(),
              "empty.txt": b"", "lower.txt": b"small letters\n", LONG255: b"255 letters\n"}
    fill(card, ["Notes From The Mac/deeper", "บันทึก"], before, gone=["gone before the kernel.txt"])
    n = [("n" * 250) + f"{i}.txt" for i in range(1, 8)]                                                    # 255 letters; 7 of them need 149 places: two clusters
    steps = [("ls", lambda g: has("Notes From The Mac/", "บันทึก/", "empty.txt  0", "lower.txt  14", "LONG.TXT  6000", LONG255 + "  12")(g) and "gone" not in g),
             ('cd "notes from the mac"', ""), ("pwd", "/Notes From The Mac"),
             ("cat A LONG FILE NAME made by the computer.TXT", "long name, from the computer"),
             ("cat deeper/../deeper/./bottom.txt", "the bottom"), ("cat ../Hello.txt", "hello from outside"),
             ("cat ../บันทึก/วันนี้.txt", has("วันนี้จากคอมพิวเตอร์")), ("cat /" + LONG255.upper(), has("255 letters")), ("cd", ""),
             ("mkdir notes", "made"), ("mkdir NOTES", "exists"), ("write /notes/today.txt from the kernel", "written"),
             ("cd notes", ""), ("pwd", "/notes"), ("cat /notes/today.txt", "from the kernel"),
             ("write สวัสดี.txt ข้อความไทย", "written"), ('write "Long Name One.txt" first', "written"), ('write "Long Name Two.txt" second', "written"),
             ("cat LONGNA~2.TXT", "second"), ("cat longna~1.txt", "first"), ("mkdir full", "made"),
             *((f"write full/{x} number {x[250]}", has("written")) for x in n),
             (f"write full/x{n[0]} too long", has("bad name")), (f"cat full/{n[6]}", has("number 7")), ("write a:b no", "bad name"),
             ("write zero", "written"), ("cat zero", ""), ("ls zero", "zero  0"), ("rm /empty.txt", "removed"),
             ('cp /long.txt "copy of long.txt"', "copied"), ("write /long.txt now short", "written"), ('ls "copy of long.txt"', "copy of long.txt  6000"),
             ("cd /", ""), ("rm notes", "is a directory"), ("rmdir notes", "not empty"), ("rmdir hello.txt", "not a directory"),
             ('rmdir "Notes From The Mac"', "not empty"), ('rm "Notes From The Mac/a long file name made by the computer.txt"', "removed"),
             ('cd "Notes From The Mac"', ""), ('rmdir "/notes from the mac"', "we are in it"),
             ("rm deeper/bottom.txt", "removed"), ("rmdir deeper", "removed"), ("cd /", ""), ('rmdir "Notes From The Mac"', "removed"),
             ("mv notes/today.txt notes/yesterday.txt", "moved"), ("mv /lower.txt /notes", "moved"), ("mv /บันทึก /notes", "moved"),
             ("cat /notes/บันทึก/วันนี้.txt", has("วันนี้จากคอมพิวเตอร์")), ("mv /notes /notes/full", "into itself"), ("mv hello.txt long.txt", "exists"),
             ('mv "notes/Long Name One.txt" "notes/long name ONE.txt"', "moved"), ("mkdir /gone", "made"), ("rmdir /gone", "removed"),
             ("rm /nothing", "no such file"), ("cat /no/where", "no such directory"), ("cd /hello.txt", "no such directory")]
    wrong = []
    with connect("10-tree", base, card) as pi:
        session(pi, steps[:1], wrong)
        if not any("??????/" in l for l in pi.screen()): wrong.append("the screen does not show the Thai name as ??????")
        session(pi, steps[1:], wrong)
    with connect("10-tree", base, card) as pi:              # power off and on
        session(pi, [("cat notes/yesterday.txt", "from the kernel"), ("cat notes/COPYOF~1.TXT", lambda g: "line 0000" in g)], wrong)
    want = {"HELLO.TXT": b"hello from outside\n", "LONG.TXT": b"now short\n", LONG255: b"255 letters\n", "notes": None, "notes/yesterday.txt": b"from the kernel\n",
            "notes/สวัสดี.txt": "ข้อความไทย\n".encode(), "notes/long name ONE.txt": b"first\n", "notes/Long Name Two.txt": b"second\n", "notes/zero": b"",
            "notes/copy of long.txt": pc.LONG, "notes/lower.txt": b"small letters\n", "notes/บันทึก": None, "notes/บันทึก/วันนี้.txt": before["บันทึก/วันนี้.txt"],
            "notes/full": None, **{f"notes/full/{x}": f"number {x[250]}\n".encode() for x in n}}
    clean, got = judge(card)
    with open(card, "rb") as f: reader = Fat(f); own = reader.tree()                    # "." and "..", and no short name twice
    if reader.odd: wrong.append(f"'.' or '..' is wrong in {reader.odd}")
    for k in sorted(set(want) | set(got)):
        if k not in got or k not in want or got[k] != want[k]: wrong.append(f"this computer: {k[:40]!r} " + ("is missing" if k not in got else "should not be there" if k not in want else "has other bytes"))
    if not clean: wrong.append("fsck says NOT clean")
    if set(own) != set(want): wrong.append("the second reader sees other names")
    return wrong, f"{len(steps) + 2} commands, {len(want)} names and their bytes read back by this computer, fsck {'clean' if clean else 'NOT clean'}"

def card_two(base, card):
    pc.make_card(card, {"HELLO.TXT": b"hello from outside\n"})
    fill(card, ["RING"], {"LOOP.TXT": b"x" * 20000, "CUT.TXT": b"y" * 20000, "E5.TXT": b"odd\n", **{f"RING/F{i:03}": b"" for i in range(126)}})     # RING: full to the last place
    with open(card, "r+b") as f:
        fat = Fat(f); top = {name: (e, at) for name, _, e, at in fat.entries(fat.root)}
        first = lambda name: le(top[name][0][20:22]) << 16 | le(top[name][0][26:28])
        def link(c, to):
            for k in range(fat.copies): f.seek((fat.fat + k * fat.length) * 512 + 4 * c); f.write(struct.pack("<I", to))
        loop, cut, ring = fat.chain(first("LOOP.TXT")), fat.chain(first("CUT.TXT")), fat.chain(first("RING"))
        link(loop[1], loop[0]); link(cut[1], 0); link(ring[-1], ring[0])
        f.seek(top["E5.TXT"][1]); f.write(b"\x05")
        for c in ring:                                      # no place may say "the end" (0): all of them "deleted", if not in use
            for i in range((fat.data + (c - 2) * fat.per) * 512, (fat.data + (c - 1) * fat.per) * 512, 32):
                f.seek(i)
                if f.read(1) == b"\0": f.seek(i); f.write(b"\xe5")
    wrong = []
    with connect("10-tree", base, card) as pi:
        session(pi, [("cat loop.txt", "broken chain"), ("cat cut.txt", "broken chain"), ("ls ring", lambda g: g.endswith("\nbroken chain")), ("mkdir ring/new", "broken chain"),
                     ("ls", has("?5.TXT  4")), ("rm loop.txt", "removed"), ("rm cut.txt", "removed"), ("rmdir ring", "not empty"),
                     ("cat hello.txt", "hello from outside")], wrong)
    return wrong, "a circle, a cut chain and a directory that leads into itself end with 'broken chain'; 0x05 is not taken for deleted"

def end_clean(card):
    with open(card, "rb") as f: return bool(Fat(f).table[7] & 8)
def card_three(base, card):
    pc.make_card(card, {"KEEP.TXT": b"never touched\n"})
    start = {"over.txt": pc.LONG, "a file that will be removed.txt": b"to be removed\n", "old name of a long file.txt": b"moved\n", "Folder/inside.txt": b"inside\n"}
    fill(card, ["Folder", "Other"], start)
    original = card + ".before"
    if pc.MAC: subprocess.run(["cp", "-c", card, original], check=True)             # a clone: it takes no room
    else: shutil.copyfile(card, original)
    log = card + ".writes"; open(log, "wb").close()
    n = [("g" * 250) + f"{i}.txt" for i in range(1, 8)]
    wrong = []
    with connect("10-tree", base, f"driver=blklogwrites,file.driver=file,file.filename={card},log.driver=file,log.filename={log}") as pi:
        session(pi, [("write over.txt the new text", "written"), ('rm "a file that will be removed.txt"', "removed"),
                     ('mv "old name of a long file.txt" "the new name of that file.txt"', "moved"), ("mkdir fresh", "made"),
                     *((f"write fresh/{x} new", has("written")) for x in n), ("mv Folder Other", "moved")], wrong)
        pi.ask_quit()
    with open(original, "rb") as f: at_first = Fat(f).tree()
    # for each path: what may be there at any moment (None: a directory)
    may = {k: {v} for k, v in at_first.items()}
    may["over.txt"].add(b"the new text\n"); may["the new name of that file.txt"] = {b"moved\n"}; may["fresh"] = {None}
    may.update({f"fresh/{x}": {b"new\n"} for x in n}); may.update({"Other/Folder": {None}, "Other/Folder/inside.txt": {b"inside\n"}})
    one_of = [["KEEP.TXT"], ["over.txt"], ["old name of a long file.txt", "the new name of that file.txt"], ["Folder/inside.txt", "Other/Folder/inside.txt"]]
    writes = 0; between = 0                                 # between: moments when ".." of the moved directory is not yet right
    two = card + ".two"; have_two = False                   # the card at the moment when the file that is moved has both names
    with open(log, "rb") as entries, open(original, "r+b") as f:
        sector = le(entries.read(512)[24:28]); entries.seek(sector)
        while True:
            head = entries.read(sector)
            if len(head) < sector: break
            where, count, flags, _ = struct.unpack("<4Q", head[:32])
            if flags: continue                              # a flush: nothing to write
            f.seek(where * sector); f.write(entries.read(count * sector)); f.flush(); writes += 1
            try:
                reader = Fat(f); now = reader.tree()
                assert set(reader.odd) <= {"Folder", "Other/Folder"}, f"'.' or '..' is wrong in {reader.odd}"
                between += bool(reader.odd)
                for k, v in now.items():
                    assert k in may and v in may[k], f"{k[:40]!r} is half made"
                for group in one_of: assert any(k in now for k in group), f"{group[0]!r} is lost"
                both = any(len(g) == 2 and all(k in now for k in g) for g in one_of)
                assert not both or not reader.table[7] & 8, "two names for one chain, and the card does not say that it was not put away"       # bit 27 of entry 1
                if both and not have_two and one_of[2][0] in now and one_of[2][1] in now:
                    have_two = True; f.flush()
                    if pc.MAC: subprocess.run(["cp", "-c", original, two], check=True)
                    else: shutil.copyfile(original, two)
            except AssertionError as e:
                wrong.append(f"power cut after write {writes}: {e}"); break
    with open(card, "rb") as a: end = Fat(a).tree()
    if "Other/Folder/inside.txt" not in end or "old name of a long file.txt" in end or end.get("over.txt") != b"the new text\n": wrong.append("the last state is not what was asked")
    if not end_clean(card): wrong.append("the card does not say that it was put away properly")
    if not have_two: wrong.append("no moment with two names was seen")
    else:                                                   # power on again: the old name is removed, another file is written, and the new name still shows its own text
        with connect("10-tree", base, two) as pi:
            session(pi, [('rm "old name of a long file.txt"', "removed"), *((f"write other{i}.txt another text", "written") for i in range(3)), ('cat "the new name of that file.txt"', "moved")], wrong)
        for name, warned in ((two, True), (card, False)):
            with pc.Pi("10-tree", base, name) as pi:
                if ("not put away properly" in pi.hears("> ", 30)) != warned: wrong.append(f"the warning at the start: {'missing' if warned else 'without a reason'}")
    if between > 2: wrong.append(f"'..' of the moved directory was wrong after {between} writes")
    if writes < 40: wrong.append(f"only {writes} writes logged")
    return wrong, f"power cut after each of {writes} writes: no old file lost or half made (mv of a directory: '..' lags for {between} of them); cut in the middle of mv: the kernel warns, and rm of one name leaves the text of the other"

def proof(pi_py, pi):
    global pc
    pc = pi_py; base = pi.base; pi.__exit__(); wrong = []; said = []
    if not pc.MAC: os.environ["LC_ALL"] = "C.UTF-8"           # mtools has to read the Thai names as UTF-8
    for k, part in enumerate((card_one, card_two, card_three), 1):
        w, s = part(base, os.path.join(pc.work, f"10-tree-{k}.card")); wrong += w; said.append(s)
    return not wrong, "; ".join(wrong[:4] if wrong else said)
