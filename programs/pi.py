#!/usr/bin/env python3
"""pi.py prove [14 16 ...]  builds the small programs and talks to each in the emulated Raspberry Pi 3 A+ (QEMU raspi3ap)
pi.py run 06 [screen]    one program; this terminal is its serial line (stop: Ctrl-A, then X); "screen" opens its monitor in a window
pi.py card 07            a folder with everything an SD card for the real board needs
pi.py lan 07 [NAME] [off]  a folder for a network boot loader (net-boot-pi): the kernel and an unsigned plan. "off": no watchdog
pi.py dis 01             its instructions
Needs: Mac: brew install qemu llvm lld    Ubuntu, Debian: apt install qemu-system-arm clang lld llvm dosfstools mtools
QEMU=/path/to/qemu-system-aarch64 takes another emulator. What passes here passes in the emulator, not on a board."""
import contextlib, glob, hashlib, os, re, shutil, socket, struct, subprocess, sys, tempfile, threading, time, urllib.request, zlib

here = os.path.dirname(os.path.abspath(__file__)); work = os.path.join(here, ".work"); os.makedirs(work, exist_ok=True)
HELPERS = {"13-works"}                                      # programs that only another one starts
HIGH = {"13-menu", "20-network"}                            # bootloaders: they move to HOME, the kernel they load takes their place
NET = {"url": "", "wire": "", "hub": False}                 # for 20: the boot file that DHCP names; a folder for the sockets of the wire; a hub instead of the adapter
MAC = sys.platform == "darwin"
class Missing(Exception): pass                              # something that this emulator does not have

def tool(name):
    if name.startswith("qemu") and os.environ.get("QEMU"): return os.environ["QEMU"]
    for d in [p for b in ("/opt/homebrew", "/usr/local") for p in (f"{b}/opt/llvm/bin", *sorted(glob.glob(f"{b}/opt/lld*/bin"), reverse=True))]:
        if os.path.exists(f"{d}/{name}"): return f"{d}/{name}"
    return shutil.which(name) or next(iter(sorted(glob.glob(f"/usr/lib/llvm-*/bin/{name}"), reverse=True)), None) or sys.exit(f"{name} is not here. {'brew install qemu llvm lld' if MAC else 'apt install qemu-system-arm clang lld llvm dosfstools mtools'}")

ALL = [f.rsplit(".", 1)[0] for f in sorted(os.listdir(here)) if re.match(r"\d\d-[a-z0-9]+\.[cS]$", f)]
ALL.sort(key=lambda p: (p[:2], p == "19-keyboard"))          # "run 19" stays the simple program that chapter 19 explains
def programs(which):                                        # "6", "06" or "06-keyboard"; 18 is two programs
    n = f"{int(which):02d}" if which.isdigit() else which
    return [p for p in ALL if (p == n or p.startswith(n + "-")) and p not in HELPERS] or sys.exit(f"no program {which}. There are: " + ", ".join(p for p in ALL if p not in HELPERS))

def build(name, changes=()):                                # changes: (file, what stands there, what shall stand there), in a copy: to show what the program does when something is wrong
    if changes:
        there = tempfile.mkdtemp(prefix="changed-", dir=work)
        for f in glob.glob(os.path.join(here, "*.[chS]")) + [os.path.join(here, "uart.inc"), os.path.join(here, "vectors.inc"), os.path.join(here, "link.ld")]: shutil.copy(f, there)
        for f, a, b in changes:
            p = os.path.join(there, f); s = open(p, encoding="utf-8").read(); assert s.count(a) == 1, (f, a); open(p, "w", encoding="utf-8").write(s.replace(a, b))
        try: return build_from(there, name, os.path.join(work, name + "-changed"))
        finally: shutil.rmtree(there)
    if name == "12-bootloader": build("03-uart")            # the kernel that it carries
    return build_from(here, name, os.path.join(work, name))
def build_from(here, name, base):
    source = next(name + e for e in (".c", ".S") if os.path.exists(os.path.join(here, name + e))); parts = [source] + ["start.S"] * source.endswith(".c"); script = open(os.path.join(here, "link.ld")).read()
    if name in HIGH: script = script.replace("0x80000;", "0x1000000;")     # it runs there, see HOME in boot.h and start.S
    open(base + ".ld", "w").write(script)
    for p in parts:
        subprocess.run([tool("clang"), "--target=aarch64-none-elf", "-mcpu=cortex-a53", "-O2", "-ffreestanding", "-mgeneral-regs-only", "-mstrict-align", "-mfix-cortex-a53-835769", "-Wall", "-Wno-main-return-type", "-Wno-unused-function",
                        *(["-DHOME"] if name in HIGH and p == "start.S" else []), "-I", here, "-I", work, "-c", os.path.join(here, p), "-o", f"{base}.{p}.o"], check=True)
    subprocess.run([tool("ld.lld"), "--fix-cortex-a53-843419", "-T", base + ".ld", *[f"{base}.{p}.o" for p in parts], "-o", base + ".elf"], check=True)
    subprocess.run([tool("llvm-objcopy"), "-O", "binary", base + ".elf", base + ".img"], check=True)
    return base
def symbol(base, name): return next(int(l.split()[0], 16) for l in subprocess.check_output([tool("llvm-nm"), base + ".elf"], text=True).splitlines() if l.endswith(" " + name))

# ---- the SD card: made, filled, checked and read by the computer's own tools, so they are the judge of what our kernel does

def sh(*c, **kw): return subprocess.run(c, check=True, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, **kw).stdout
@contextlib.contextmanager
def attached(card, *how):                                   # Mac. how: noMount, readOnly
    new = subprocess.run(["diskutil", "image", "attach", "--help"], capture_output=True).returncode == 0          # since macOS 26; before, hdiutil
    out = sh("diskutil", "image", "attach", "--nobrowse", *("--" + h for h in how), card) if new else sh("hdiutil", "attach", "-imagekey", "diskimage-class=CRawDiskImage", "-nobrowse", *("-" + h.lower() for h in how), card)
    disk = re.search(r"/dev/disk\d+", out)[0]; time.sleep(.3)
    try: yield disk
    finally:
        for left in range(9, -1, -1):                       # now and then the Mac still looks at the disk
            if subprocess.run(["diskutil", "eject", disk], capture_output=True).returncode == 0: break
            if not left: raise OSError(f"{card} is still attached as {disk}")
            time.sleep(.5)
def volume(disk): return re.search(r"Mount Point: +(/\S.*)", sh("diskutil", "info", disk + "s1"))[1]
def make_card(card, files):                                 # one FAT32 partition of 511 MB, clusters of 4 KB
    first, blocks = 2048, 1 << 20; mbr = bytearray(512); mbr[446:462] = bytes([0, 0xFE, 0xFF, 0xFF, 0x0C, 0xFE, 0xFF, 0xFF]) + first.to_bytes(4, "little") + (blocks - first).to_bytes(4, "little"); mbr[510:] = b"\x55\xaa"
    with open(card, "wb") as f: f.truncate(blocks * 512)
    if MAC:
        with open(card, "r+b") as f: f.write(mbr)
        with attached(card, "noMount") as disk: sh("newfs_msdos", "-F", "32", "-c", "8", "-v", "COURSE", disk.replace("/dev/", "/dev/r") + "s1")
        with attached(card) as disk:
            for name, data in files.items(): open(os.path.join(volume(disk), name), "wb").write(data)
    else:
        sh(tool("mkfs.vfat"), "--offset", str(first), "-F", "32", "-s", "8", "-n", "COURSE", card, str((blocks - first) // 2))
        with open(card, "r+b") as f: f.write(mbr)
        for name, data in files.items(): subprocess.run([tool("mcopy"), "-o", "-i", card + "@@1M", "-", "::" + name], input=data, check=True)
    return card
def judge(card, name):                                      # (is the file system in order, what stands in this file), said by the computer
    if MAC:
        with attached(card, "noMount") as disk: check = subprocess.run(["fsck_msdos", "-n", disk.replace("/dev/", "/dev/r") + "s1"], capture_output=True, text=True)
        with attached(card, "readOnly") as disk: return check.returncode == 0, open(os.path.join(volume(disk), name)).read()
    part = card + ".part"
    with open(card, "rb") as a, open(part, "wb") as b: a.seek(1 << 20); shutil.copyfileobj(a, b, 1 << 24)
    check = subprocess.run([tool("fsck.vfat"), "-n", part], capture_output=True, text=True); os.unlink(part); return check.returncode == 0, sh(tool("mtype"), "-i", card + "@@1M", "::" + name)
def summed(image): data = open(image, "rb").read(); data += bytes(-len(data) % 4); return data + zlib.crc32(data).to_bytes(4, "little")        # what 13 loads carries its sum at the end

def user_programs():                                        # the programs that 21-egg loads from the card: flat, first instruction first
    files = {}
    for f in sorted(glob.glob(os.path.join(here, "egg-user", "*.S"))):
        n = os.path.basename(f)[:-2]; o = os.path.join(work, n + ".user.o"); b = os.path.join(work, n + ".user.bin")
        subprocess.run([tool("clang"), "--target=aarch64-none-elf", "-c", f, "-o", o], check=True); subprocess.run([tool("llvm-objcopy"), "-O", "binary", o, b], check=True)
        files[n.upper() + ".BIN"] = open(b, "rb").read()
    return files

LONG = b"".join(b"line %04d of a file that is longer than one cluster\n" % n for n in range(200))[:6000]
def card_for(name):
    p = os.path.join(work, name + ".card")
    if name == "10-tree": return make_card(p, {"HELLO.TXT": b"hello from outside\n"})          # for "run"; its proof makes its own cards
    if name == "13-menu":                                   # three cards: b hangs, b works, b has one wrong bit
        a, hangs, works = (summed(build(n) + ".img") for n in ("03-uart", "01-kernel", "13-works")); wrong = bytearray(works); wrong[100] ^= 1
        for more, b in (("-works", works), ("-wrong", wrong), ("", hangs)): make_card(os.path.join(work, name + more + ".card"), {"KERNELA.IMG": a, "KERNELB.IMG": b})
        return p
    if name == "21-egg": return make_card(p, {**user_programs(), "BIG.TXT": b"x" * 70000})
    return make_card(p, {"HELLO.TXT": b"hello from outside\n", "LONG.TXT": LONG})

def board(name, base, card=None):                           # what is plugged into the emulated board
    more = ["-drive", f"{card},if=sd" if card.startswith("driver=") else f"file={card},if=sd,format=raw"] if card else []
    if name == "18-i2c": more = ["-device", "tmp105,id=heat,bus=i2c-bus.1,address=0x48"]
    if name == "18-spi": more = ["-device", "w25q80bl,bus=spi"]
    if name == "19-usb": more = ["-device", "usb-kbd,bus=usb-bus.0,port=1"]
    if name == "19-keyboard": more = [o for d in ("usb-hub,id=hub,port=1", "usb-mouse,id=mouse,port=1.1", "usb-kbd,id=first,port=1.2") for o in ("-device", d + ",bus=usb-bus.0")]
    if name == "20-network":                                # a USB LAN adapter, and behind it a network that QEMU plays
        if NET["hub"]: return [tool("qemu-system-aarch64"), "-M", "raspi3ap", "-device", "usb-hub,bus=usb-bus.0,port=1", "-kernel", base + ".img"]
        more = ["-device", "usb-net,netdev=n,bus=usb-bus.0,port=1,mac=52:54:00:12:34:56", "-netdev", "user,id=n" + (f",bootfile={NET['url']}" if NET["url"] else "")]
        if NET["wire"]:                                     # every frame for the board goes out through one socket and comes back through another
            for end in ("out", "back"): more += ["-chardev", f"socket,id={end},path={NET['wire']}/{end},server=on,wait=off"]
            more += ["-object", "filter-redirector,id=f1,netdev=n,queue=tx,outdev=out", "-object", "filter-redirector,id=f2,netdev=n,queue=tx,indev=back"]
    if name == "11-level": more = ["-device", f"loader,addr={symbol(base, 'nothing'):#x},data=0xDEADBEEF,data-len=4"]      # rubbish in .bss, as after a warm start
    return [tool("qemu-system-aarch64"), "-M", "raspi3ap", *more, *(o for d in CHECK if name == "00-check" for o in ("-device", d + ",bus=usb-bus.0")), "-kernel", base + ".img"]
CARDS = {"00-check", "08-sdcard", "09-fat32", "10-files", "10-tree", "13-menu", "13-reset", "21-egg"}

class Pi:
    def __init__(self, name, base, card=None):
        self.dir = tempfile.mkdtemp(dir="/tmp"); path = self.dir + "/m"; self.base = base; self.left = ""
        self.p = subprocess.Popen([*board(name, base, card), "-display", "none", "-serial", "stdio", "-monitor", f"unix:{path},server=on,wait=off"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=open(base + ".log", "wb"))
        os.set_blocking(self.p.stdout.fileno(), False); self.m = socket.socket(socket.AF_UNIX)
        for _ in range(50):
            try: self.m.connect(path); break
            except OSError: time.sleep(.1)
            if self.p.poll() is not None and not os.path.exists(path): time.sleep(.1)
        else: self.__exit__(); raise Missing((open(base + ".log").read().strip() or "the emulator does not start").split(": ", 1)[-1])
        self.m.settimeout(60); self.until()
    def __enter__(self): return self
    def ask_quit(self): self.m.sendall(b"quit\n"); self.p.wait(10)              # in order, so that all it has to write is written
    def __exit__(self, *_): self.p.kill(); self.p.wait(); shutil.rmtree(self.dir, ignore_errors=True)
    def until(self):
        s = b""
        while not s.endswith(b"(qemu) "): s += self.m.recv(65536)
        return s.decode(errors="replace")
    def ask(self, line): self.m.sendall(line.encode() + b"\n"); return self.until()
    def word(self, address): return int(re.findall(r": (0x[0-9a-f]+)", self.ask(f"xp /1wx {address:#x}"))[-1], 16)
    def says(self, seconds=1.0): time.sleep(seconds); s, self.left = self.left + (self.p.stdout.read() or b"").decode(errors="replace"), ""; return s
    def hears(self, what, limit=20):                        # all it said up to these words, or until the time is over. "class ... \n": first this, then that
        end = time.time() + limit; s = ""; first, _, then = what.partition(" ... ")
        while True:
            s += self.says(.05); k = s.find(first); k = k if k < 0 else s.find(then, k + len(first))
            if k >= 0: k += len(then); self.left = s[k:]; return s[:k]
            if time.time() > end: return s
    def types(self, text): self.p.stdin.write(text.encode()); self.p.stdin.flush()
    def picture(self): f = self.base + ".ppm"; self.ask(f"screendump {f}"); time.sleep(.3); raw = open(f, "rb").read(); w, h = map(int, raw.split(b"\n", 3)[1].split()); return w, h, raw[-w * h * 3:]
    def screen(self):                                       # reads the letters off the picture: every place of 8 x 8 pixels is compared with the font
        w, h, px = self.picture(); font = {tuple(int(v, 16) for v in re.findall(r"0x(\w\w)", l)): chr(32 + k) for k, l in enumerate(l for l in open(os.path.join(here, "font.h")) if l.startswith("    {"))}
        at = lambda x, y: px[(y * w + x) * 3:(y * w + x) * 3 + 3] == b"\xff\xff\xff"            # both ends: without the second, each look copies the rest of the picture
        return [("".join(font.get(tuple(sum(at(c + x, r + y) << x for x in range(8)) for y in range(8)), "?") for c in range(0, w, 8))).rstrip() for r in range(0, h, 8)]
    def shows(self, what, limit=20):                        # the screen, once these words are on it
        end = time.time() + limit
        while True:
            s = self.screen()
            if any(what in l for l in s) or time.time() > end: return s

# ---- one proof for each program: (passed, what came back)

def kernel(pi):
    time.sleep(.5); r = pi.ask("info registers"); pc = int(re.search(r"PC=([0-9a-f]+)", r)[1], 16)
    return pc == 0x80000 and os.path.getsize(pi.base + ".img") == 4, f"pc = {pc:#x}, {re.search(r'EL[0-3]', r)[0]}"
def gpio(pi):
    time.sleep(.3); f = pi.word(0x3F200008) >> 27 & 7; seen = set()
    for _ in range(80): seen.add(pi.word(0x3F200034) >> 29 & 1); time.sleep(.02)
    return f == 1 and seen == {0, 1}, f"GPFSEL2 bits 29-27 = {f:03b}, GPLEV0 bit 29 was {sorted(seen)}"
def uart(pi): s = pi.hears("\n"); return s == "Hello\n", f"serial line: {s!r}"
def framebuffer(pi):
    time.sleep(1.5); ask = symbol(pi.base, "ask"); code, first, pitch = (pi.word(ask + 4 * i) for i in (1, 23, 28)); w, h, px = pi.picture(); at = lambda x, y: tuple(px[(y * w + x) * 3:][:3])
    pi.__exit__(); base = build("10-files", [("screen.h", "0x40001, 8", "0x4FFFF, 8")])            # the firmware does not know this tag: no picture. The kernel lives on, and says so
    with Pi("10-files", base) as no: said = no.hears("firmware\n", 5); no.types("help\r"); time.sleep(4); lives = no.word(0x80000) == int.from_bytes(open(base + ".img", "rb").read(4), "little")
    return (w, h) == (640, 480) and at(320, 240) == (255, 255, 255) and at(5, 5) == (0x20, 0x60, 0xC0) and said == "no picture from the firmware\n" and lives, f"answer {code:#x}, base {first:#x}, pitch {pitch}, picture {w} x {h}, 0x2060C0 is shown as rgb{at(5, 5)}; a firmware without a picture: {said!r}, kernel {'whole' if lives else 'WRITTEN OVER'}"
def console(pi):
    s = pi.shows("ready"); want = [f"line {n}" for n in range(45, 101)] + ["0123456789" * 8, "0123456789", "ready"]
    return s[-len(want):] == want or s[:len(want)] == want, f"{len(s)} rows, the first says {s[0]!r}, the last {s[-1]!r}, a long line goes on in the next row"
def keyboard(pi): time.sleep(.5); pi.types("cat"); s = pi.hears("cat"); return s == "cat", f"typed 'cat', came back: {s!r}"
def shell(pi):
    pi.shows(">"); pi.types("help\recxo\x7f\x7fho hi there\rcaat\r"); s = [l for l in pi.shows("try") if l]
    ok = s == ["OS v1", "> help", "help, clear, echo", "> echo hi there", "hi there", "> caat", "caat? try help", ">"]; pi.types("clear\r"); time.sleep(.7); after = [l for l in pi.screen() if l]
    for c in "echo " + "a" * 74 + "\x7f" * 10 + "\r": pi.types(c); time.sleep(.02)          # one letter over the edge, then back over it
    time.sleep(.7); edge = [l for l in pi.screen() if l] == ["> echo " + "a" * 64, "a" * 64, ">"]
    return ok and after == [">"] and edge, " / ".join(s[:5]) + f" / after clear: {after}; backspace over the edge of the screen {'ok' if edge else 'WRONG'}"
def sdcard(pi):
    s = pi.hears("\n").strip(); block = open(os.path.join(work, "08-sdcard.card"), "rb").read(512 * 10)[-512:]; same = block == bytes(i * 7 & 255 for i in range(512))
    pi.__exit__(); short = os.path.join(work, "08-short.card"); open(short, "wb").write(bytes(510) + b"\x55\xaa" + bytes(4096 - 512)); bad = {}         # no card at all; and one that ends before block 9
    for what, card, last in (("no card", None, "answer it\n"), ("a card of 8 blocks", short, "answering\n")):
        with Pi("08-sdcard", pi.base, card) as wrong: bad[what] = wrong.hears("answer ... \n", 25).strip().replace("\n", " / ")
    ok = bad["no card"] == "CMD8 000 no card, or it does not answer" and bad["a card of 8 blocks"].endswith("the card gave an error, or stopped answering")
    return s == "CMD8 1aa end 55aa type 0c block 9 wrong 000" and same and ok, s + (", and this computer finds the block in the image" if same else ", but the image does not have it") + f"; {bad}"
def fat32(pi):
    s = pi.hears("sum  ... \n"); l = s.strip().split("\n"); pi.__exit__(); bad = {}
    for name in ("LONG.TXT", None):
        card = card_for("09-fat32"); circle(card, name)
        with Pi("09-fat32", pi.base, card) as wrong: bad[name] = wrong.hears("sum  ... \n" if name is None else "broken chain\n", 8).strip().split("\n")
    file, root = bad.values(); ok = re.fullmatch(r"000\d > broken chain", file[-1]) and root[-1] == l[-1]
    return "HELLO   TXT" in s and f"size {len(LONG):06x}" in s and s.endswith(f"end, sum {sum(LONG):08x}\n") and l[-1].count(">") == 2 and bool(ok), " / ".join(l) + f"; a file in a circle: {file[-1][:60]!r}; the root in a circle: {'it ends' if root[-1] == l[-1] else 'NO END'}"
def circle(card, name):                                     # the first cluster of this file (None: of the root directory) leads to itself
    sys.path.insert(0, here); from tree_proof import Fat, le
    with open(card, "r+b") as f:
        fat = Fat(f); first = {n: le(e[20:22]) << 16 | le(e[26:28]) for n, _, e, _ in fat.entries(fat.root)}.get(name, fat.root)
        for k in range(fat.copies): f.seek((fat.fat + k * fat.length) * 512 + 4 * first); f.write(first.to_bytes(4, "little"))
        if name is None:                                    # no place may say "the end": each free one is "deleted" now
            for i in range((fat.data + (fat.root - 2) * fat.per) * 512, (fat.data + (fat.root - 1) * fat.per) * 512, 32):
                f.seek(i)
                if f.read(1) == b"\0": f.seek(i); f.write(b"\xe5")
def files(pi):
    card = os.path.join(work, "10-files.card"); pi.shows(">"); pi.types("write note.txt kept on the card\r"); one = pi.shows("written"); pi.types("ls\r"); listed = pi.shows("NOTE    TXT"); pi.__exit__()
    with Pi("10-files", pi.base, card) as again: again.shows(">"); again.types("cat note.txt\r"); two = again.shows("kept on")
    full = make_card(os.path.join(work, "10-files-full.card"), {"BIG.TXT": b"x" * 70000}); before = root_full(full)          # the directory has no place left
    with Pi("10-files", pi.base, full) as pi: pi.shows(">"); pi.types("write new.txt one\r"); no = pi.shows("is full"); pi.types("clear\r"); time.sleep(1); pi.types("cat big.txt\r"); big = pi.shows("too big")
    left = root_full(full) - before; whole = judge(full, "BIG.TXT")[0]; refused = any("the card is full" in l for l in no) and any("too big" in l for l in big)
    odd = os.path.join(work, "10-files-odd.card"); odd_card(odd)
    with Pi("10-files", pi.base, odd) as pi: pi.shows(">"); pi.types("write new.txt one\r"); pi.shows("written")
    kept = odd_card(odd, look=True)
    clean, text = judge(card, "NOTE.TXT"); return refused and left == 0 and kept and whole and "written" in one and "NOTE    TXT 17" in listed and "kept on the card" in two and text == "kept on the card\n" and clean, f"after power off and on: {[l for l in two if 'kept' in l]}; this computer reads {text!r}, its fsck says {'clean' if clean else 'NOT clean'}; no place in the directory: refused {refused}, {left} clusters lost, fsck {'clean' if whole else 'NOT clean'}; the top 4 bits of the FAT and an FSInfo in block 7 {'as they have to be' if kept else 'WRONG'}"
def odd_card(card, look=False):                             # FSInfo in block 7, something else in block 1, and top bits in the FAT that nobody may change. look: is all that right after a write?
    sys.path.insert(0, here); from tree_proof import Fat, le
    if not look: make_card(card, {})
    with open(card, "r+b") as f:
        fat = Fat(f); part = 2048; info = fat.read(part + 1)
        if look: table = [le(fat.table[i:i + 4]) for i in range(8, 200, 4)]; return fat.read(part + 1) == b"not yours" + bytes(503) and fat.read(part + 7)[488:496] == b"\xff" * 8 and all(e >> 28 == 5 for e in table) and any(e == 0x5FFFFFFF for e in table)
        f.seek((part + 7) * 512); f.write(info); f.seek((part + 1) * 512); f.write(b"not yours" + bytes(503)); f.seek(part * 512 + 48); f.write(b"\x07\0")
        for k in range(fat.copies):
            for c in range(2, 50): f.seek((fat.fat + k * fat.length) * 512 + 4 * c); f.write((le(fat.table[4 * c:4 * c + 4]) & 0x0FFFFFFF | 5 << 28).to_bytes(4, "little"))
def root_full(card):                                        # puts an empty file into every free place of the root directory; how many clusters are in use
    sys.path.insert(0, here); from tree_proof import Fat, le
    with open(card, "r+b") as f:
        fat = Fat(f); at = (fat.data + (fat.chain(fat.root)[-1] - 2) * fat.per) * 512; f.seek(at); places = f.read(fat.per * 512)
        for i in range(0, len(places), 32):
            if places[i] in (0, 0xE5): f.seek(at + i); f.write(f"FULL{i // 32:04}TXT".encode() + b"\x20" + bytes(20))
        return sum(le(fat.table[i:i + 4]) & 0x0FFFFFFF != 0 for i in range(0, len(fat.table), 4))
def egg(pi):
    card = os.path.join(work, "21-egg.card"); said = []; clock = lambda: (re.findall(r"\d\d:\d\d:\d\d$", pi.screen()[0]) or [""])[0]
    def has(what, limit=20): s = pi.shows(what, limit); said.append(any(what in l for l in s)); return s
    def command(line, answer): pi.types(line + "\r"); return has(answer)
    s = has("EL1, mmu"); start = any(l.startswith("OS v4") for l in s) and "EL1, mmu 1, cache 1" in s
    fb = pi.word(symbol(pi.base, "base")); device = pi.word(symbol(pi.base, "l2") + (fb >> 21) * 8) >> 2 & 7 == 1
    one = clock()
    for c in "echo typed while the clock runs\r": pi.types(c); time.sleep(.06)
    has("> echo typed while the clock runs"); two = clock(); ticks = "" < one < two
    command("ls", "PEEK    BIN"); command("write note.txt kept on the card", "written")
    command("run hello.bin", "hello from EL0")
    command("cat big.txt", "bigger than 64 KB"); command("cat none.txt", "no such file")
    pi.types("clear\r"); peek = command("run peek.bin", "stopped: it touched the kernel, class 24 at 00080000")
    refused = "the kernel does not print its memory for me" in peek and "I have read the kernel" not in peek
    command("echo still here", "still here")
    pi.types("clear\r"); command("run spin.bin", "spinning"); three = clock(); time.sleep(1.5); four = clock(); ticks = ticks and "" < three < four
    pi.types("\x03"); has("stopped: Ctrl-C")
    pi.types("clear\r"); command("run hello.bin", "hello from EL0")
    command("echo and again", "and again"); left = sum(bin(pi.word(symbol(pi.base, "used") + i)).count("1") for i in range(0, 512, 4)); pi.__exit__()
    with Pi("21-egg", pi.base, card) as again: again.shows("EL1, mmu"); again.types("cat note.txt\r"); kept = "kept on the card" in again.shows("kept on the card")
    clean, text = judge(card, "NOTE.TXT")
    ok = start and device and ticks and refused and all(said) and left == 0 and kept and text == "kept on the card\n" and clean
    return ok, f"EL1 mmu cache {start}, picture is device memory {device}; clock {one} -> {two} while typing, {three} -> {four} while a program spins; program printed, peek stopped {refused}, Ctrl-C; {said.count(True)}/{len(said)} answers, {left} pages not given back; after power off and on: {kept}, fsck {'clean' if clean else 'NOT clean'}"
def level(pi): s = pi.hears("\n").strip(); return s == "EL2 _start 00080000 bss 00000000", s + " (there was 0xDEADBEEF before)"
def bootloader(pi):
    s = pi.hears("\n"); is_ = [pi.word(0x80000), pi.word(0x1000000)]; want = [int.from_bytes(open(f, "rb").read(4), "little") for f in (os.path.join(work, "03-uart.img"), pi.base + ".img")]
    return s == "Hello\n" and is_ == want, f"the kernel it started says {s!r} and lies at 0x80000; the bootloader is at 0x1000000"
def menu(pi):
    card = os.path.join(work, "13-menu%s.card"); one = pi.hears("Hello\n"); pi.__exit__()                                                      # nobody types: a
    with Pi("13-menu", pi.base, card % "") as pi: pi.hears("? "); pi.types("b"); pi.hears("b: "); t = time.time(); two = pi.hears("up, "); t = time.time() - t; two += pi.hears("Hello\n")       # b hangs, the watchdog comes
    with Pi("13-menu", pi.base, card % "-wrong") as pi: pi.hears("? "); pi.types("b"); four = pi.hears("Hello\n")
    ok = one == "a or b? a: Hello\n" and two == "b did not come up, a or b? a: Hello\n" and four == "b: wrong sum, a: Hello\n"; s = f"nobody types: {one!r}; b hangs, after {t:.1f} s: {two!r}; one wrong bit in b: {four!r}"
    if t < 2: return ok, s + "; this QEMU resets at once, only from 11.2 on it counts, so the rest is not tried"
    with Pi("13-menu", pi.base, card % "-works") as pi: pi.hears("? "); pi.types("b"); three = pi.hears("works\n"); time.sleep(7); three += pi.says(0); pi.ask("system_reset"); three += pi.hears("works\n")          # longer than the watchdog waits; then b is the usual one
    return ok and 4 < t < 9 and three == "b: this is b, it works\na or b? b: this is b, it works\n", s + f"; b works: {three!r}"
def reset(pi):
    said = pi.hears("? ")
    for key in "krfr": pi.types(key); said += pi.hears("? ")                                                                                   # keep, restart, factory reset, restart
    return said == "nothing kept\nk, r or f? keep\nk, r or f? restart\nkept\nk, r or f? factory reset\nnothing kept\nk, r or f? restart\nnothing kept\nk, r or f? ", said.strip().replace("\n", " / ")
def interrupt(pi):
    first = pi.hears("\n"); time.sleep(.2); pi.types("cat"); s = pi.says(3.3); dots = s.count("."); return first == "EL1\n" and s.replace(".", "") == "cat" and 3 <= dots <= 4, f"{first.strip()}; in 3.5 s: {s!r}: one dot for a second, the letters come between them"
def scheduler(pi):
    pi.hears("B"); s = pi.says(2); runs = re.findall(r"A+|B+", s); return len(runs) > 50 and set(s) == {"A", "B"}, f"{len(runs)} changes in 2 s: {s[:48]}..."
def mmu(pi): s = pi.hears("class ... \n"); return s == "mmu 1 cache 1\npage 801000 same\n0x403010 is 801010: 12345678\nclass 25 at 00404000\n", s.strip().replace("\n", " / ")
def syscall(pi): s = pi.hears("class ... \n"); return s == "hello from EL0\nclass 24 at 00080000\n", s.strip().replace("\n", " / ")
def i2c(pi):
    cold = pi.hears("\n").strip(); pi.ask("qom-set /machine/peripheral/heat temperature 25000"); pi.says(.7); warm = pi.says().split("\n")[-2]
    return (cold, warm) == ("read 0000", "read 1900"), f"{cold} at 0 degrees, {warm} at 25 degrees"
def spi(pi): s = pi.hears("\n").strip(); return s == "id ef4014", s + ": Winbond W25Q80BL"
def usb(pi):
    first = pi.hears("\n"); s = "sendkey "
    for k in ("h", "e", "l", "l", "o", "spc", "u", "s", "b"): pi.ask(s + k); time.sleep(.25)
    typed = pi.says(.5); return "class 3 keyboard" in first and typed == "hello usb", f"{first.strip()}; the emulated keyboard types 'hello usb', came: {typed!r}"
@contextlib.contextmanager
def web(files):                                             # the computer's side of 20: a small HTTP server on 127.0.0.1, which the board sees as 10.0.2.2
    server = socket.create_server(("127.0.0.1", 0)); asked = []
    def serve():
        while True:
            try: c = server.accept()[0]
            except OSError: return
            with c, contextlib.suppress(OSError):
                c.settimeout(5); q = b""
                while b"\r\n\r\n" not in q and (more := c.recv(4096)): q += more
                asked.append(q.split(b"\r\n")[0].decode(errors="replace")); name = asked[-1].split(" ")[1] if " " in asked[-1] else ""
                status, body, length = files.get(name, ("404 Not Found", b"no\n", None))
                c.sendall(f"HTTP/1.0 {status}\r\nContent-Length: {len(body) if length is None else length}\r\n\r\n".encode() + body)
    threading.Thread(target=serve, daemon=True).start()
    try: yield server.getsockname()[1], asked
    finally: server.close()

def lying(f):                                               # an IPv4 frame that says it is 65535 byte long, with a right header checksum
    head = bytearray(f[14:34]); head[2:4] = b"\xff\xff"; head[10:12] = b"\0\0"; total = sum(struct.unpack(">10H", head))
    while total >> 16: total = (total & 0xFFFF) + (total >> 16)
    head[10:12] = (~total & 0xFFFF).to_bytes(2, "big"); return f[:14] + bytes(head) + f[34:]

def false_reset(f):                                               # the same segment as a RST without data, with a number that is far too old
    ip = bytearray(f[14:34]); ip[2:4] = b"\0\x28"; ip[10:12] = b"\0\0"; t = bytearray(f[34:54]); t[4:8] = (int.from_bytes(t[4:8], "big") - 1000000 & 0xFFFFFFFF).to_bytes(4, "big"); t[12:14] = b"\x50\x04"; t[16:18] = b"\0\0"
    def checksum(b):
        n = sum(struct.unpack(f">{len(b) // 2}H", b))
        while n >> 16: n = (n & 0xFFFF) + (n >> 16)
        return (~n & 0xFFFF).to_bytes(2, "big")
    ip[10:12] = checksum(ip); t[16:18] = checksum(bytes(ip[12:20]) + b"\0\x06\0\x14" + bytes(t)); return (f[:14] + bytes(ip) + bytes(t)).ljust(60, b"\0")

def bad_wire(folder, done, asked_at):                                 # a bad network between QEMU and the board: it loses, turns round and damages frames
    ends = []
    for end in ("out", "back"):
        s = socket.socket(socket.AF_UNIX); s.connect(f"{folder}/{end}"); ends.append(s)
    from_, to = ends
    def send(frame): to.sendall(len(frame).to_bytes(4, "big") + frame)
    def exactly(n):
        b = b""
        while len(b) < n:
            more = from_.recv(n - len(b))
            if not more: raise OSError
            b += more
        return b
    def work():
        data, held, offers = 0, None, 0
        with contextlib.suppress(OSError):
            while True:
                f = exactly(int.from_bytes(exactly(4), "big")); ip = f[12:14] == b"\x08\x00"
                if ip and f[23] == 17 and f[36:38] == b"\x00\x44":       # DHCP to the board
                    offers += 1; asked_at.append(time.time())
                    if offers == 3: done.append("lost 3 DHCP offers")
                    if offers <= 3: continue
                if ip and f[23] == 6 and int.from_bytes(f[16:18], "big") > 40:       # TCP with data
                    data += 1
                    if data == 2: done.append("sent a false RST"); send(false_reset(f))
                    if data == 3: done.append("lost a segment"); continue
                    if data == 6: held = f; continue
                    if data == 9: done.append("damaged a segment"); f = f[:-1] + bytes([f[-1] ^ 1])
                    if data == 12:                          # two frames that lie about their length, then the true one
                        done.append("sent wrong lengths"); send(lying(f)); send(f[:60])
                send(f)
                if held and data > 6: done.append("turned two segments round"); send(held); held = None
    threading.Thread(target=work, daemon=True).start()
    return ends

# QEMU has no adapter like the ones one can buy. This kernel is net-usb.h as it is, but its registers are played by the lines below: a
# controller, and an RTL8153 at high speed as its data sheet and lsusb describe it. It shows our logic, not the timing of a board
REALTEK = r"""
#include "pi.h"
static volatile u32 *reg(u64 a);
#undef REG
#define REG(a) (*reg(a))
#include "net-usb.h"
static void number(u32 v) { if (v >= 10) number(v / 10); put('0' + v % 10); }
static volatile u32 r[0x240];
static const u8 device[18] = { 18, 1, 0x10, 2, 0, 0, 0, 64, 0xDA, 0x0B, 0x53, 0x81, 0x01, 0x30, 1, 2, 6, 2 };
static const u8 own[39] = { 9, 2, 39, 0, 1, 1, 0, 0xA0, 128,  9, 4, 0, 0, 3, 255, 255, 0, 0,  7, 5, 0x81, 2, 0, 2, 0,  7, 5, 2, 2, 0, 2, 0,  7, 5, 0x83, 3, 2, 0, 8 };
static const u8 ecm[80] = { 9, 2, 80, 0, 2, 2, 0, 0xA0, 128,  9, 4, TALKS, 0, 1, 2, 6, 0, 5,  5, 0x24, 0, 0x10, 1,  5, 0x24, 6, TALKS, 1,
    13, 0x24, 15, 3, 0, 0, 0, 0, 0xEA, 5, 0, 0, 0,  7, 5, 0x83, 3, 16, 0, 8,  9, 4, 1, 0, 0, 10, 0, 0, 0,  9, 4, 1, 1, 2, 10, 0, 0, 4,  7, 5, 0x81, 2, 0, 2, 0,  7, 5, 2, 2, 0, 2, 0 };
static const u8 name[26] = { 26, 3, '0', 0, '0', 0, 'E', 0, '0', 0, '4', 0, 'C', 0, '6', 0, '8', 0, '0', 0, '0', 0, '0', 0, '1' };
static u32 at, chosen, alt, filter, only_own, plugged = 1, polls, outs, ins, tries, t_in, t_out, t_say, was_reset, held;
static u8 asked[8], out_frame[4096], a_frame[FRAME] BUFFER;

static u32 told(u8 *to, const u8 *from, u32 size, u32 n) { if (n > size) n = size; for (u32 i = 0; i < n; i++) to[i] = from[i]; return n; }
static u32 answer(u8 *to, u32 n) {                  // what the device says to a request
    u32 value = asked[2] | asked[3] << 8, most = asked[6] | asked[7] << 8;
    if (n > most) n = most;
    if (value == 0x100) { n = told(to, device, 18, n); if (n > 17 && only_own) to[17] = 1; return n; }
    if (value == 0x200) return told(to, own, 39, n);
    if (value == 0x201) return told(to, ecm, 80, n);
    return value == 0x303 ? told(to, name, 26, n) : 0;
}
static u32 left(u32 c, u32 taken, u32 bytes, u32 flips) {       // the size register afterwards: next pid, packets and bytes that did not go
    u32 s = SIZE(c), pid = s >> 29 & 3;
    if (flips & 1) pid ^= 2;
    return SIZE(c) = pid << 29 | ((s >> 19 & 0x3FF) - taken) << 19 | ((s & 0x7FFFF) - bytes);
}
static u32 played(u32 c) {                          // one look at a running channel: what HAPPENED says, 0 = still running
    u32 h = CHANNEL(c), ep = h >> 11 & 15, in = h >> 15 & 1, most = h & 0x7FF, n = SIZE(c) & 0x7FFFF, pid = SIZE(c) >> 29 & 3;
    u8 *data = (u8 *)(u64)(MEMORY(c) & 0x3FFFFFFF);
    if (h & 1 << 30) return 2;
    if ((h >> 22 & 127) != at) return 0x82;         // nobody answers there
    if (!ep) {
        if (pid == SETUP) {
            if (++tries % 5 == 0) return 0x82;      // a packet was damaged
            for (u32 i = 0; i < 8; i++) asked[i] = data[i];
            u32 what = asked[1], value = asked[2] | asked[3] << 8;
            if (what == 9) chosen = value;
            if (what == 11) alt = asked[4] == 1 ? value : 0, t_in = t_out = 0;
            if (what == 0x43) { if (asked[4] == TALKS) filter = value; }
            return 3;
        }
        if (asked[1] == 0x43 && asked[4] != TALKS) return 0xA;                  // STALL
        if (in && n) left(c, 1, answer(data, n), 1);
        if (asked[1] == 5 && in) at = asked[2];     // the new address counts after the receipt
        return 3;
    }
    if (ep == 3 && in) {
        static const u8 speeds[16] = { 0xA1, 0x2A, 0, 0, TALKS, 0, 8, 0, 0, 0xE1, 0xF5, 5, 0, 0xE1, 0xF5, 5 };
        u8 word[8] = { 0xA1, 0, 0, 0, TALKS };
        if (chosen != 2 || (h >> 18 & 3) != BY_INTERRUPT) return 0xA;
        polls++;
        if (polls % 4) return 0x12;                 // NAK
        if (pid != t_say) return 0x402;
        t_say ^= 2; word[2] = polls >= 40 && plugged;
        left(c, 1, polls == 8 ? told(data, speeds, 16, n) : told(data, word, 8, n), 1);
        return 3;
    }
    if (chosen != 2 || alt != 1 || filter != 0x0C || most != 512) return 0x12;  // the data interface is not on
    if (ep == 2 && !in) {                           // it takes one packet, then has no room for a while: NYET, NAK, NAK, then the rest
        u32 packets = n ? (n + 511) / 512 : 1, take = packets, turn = outs++ % 4;
        if (turn == 0 && packets > 1) take = 1;
        else if (turn == 1 || turn == 2) return 0x12;
        for (u32 i = 0; i < take; i++) {
            u32 size = n - i * 512 > 512 ? 512 : n - i * 512;
            if (pid != t_out) { say("wrong pid out\n"); return 0x82; }          // a real device would throw the packet away in silence
            for (u32 k = 0; k < size; k++) out_frame[held + k] = data[i * 512 + k];
            held += size; pid ^= 2; t_out ^= 2;
            if (size < 512) {
                u32 good = 1;
                for (u32 k = 0; k < held; k++) good &= out_frame[k] == (u8)(k * 7 + held);
                say("sent "); number(held); say(good ? " whole\n" : " BROKEN\n"); held = 0;
            }
        }
        left(c, take, 0, take);                     // the bytes are those that the controller has fetched, not those that went: useless
        return take < packets ? 0x62 : 3;
    }
    if (ep == 1 && in) {                            // nothing yet; a transfer that breaks off after one packet; its rest, which is no frame; one of 1024; one of 1514
        static const u32 frames[] = { 700, 1024, 1514 };
        u32 turn = ins++;
        if (turn < 3) return 0;
        if (pid != t_in) { say("wrong pid in\n"); t_in ^= 2; return 0x402; }
        if (turn == 3) { t_in ^= 2; left(c, 1, 512, 1); return 0x82; }
        if (turn > 6) return 0;
        u32 size = frames[turn - 4], packets = size / 512 + 1;
        for (u32 i = 0; i < size; i++) data[i] = i * 7 + size;
        if (packets & 1) t_in ^= 2;
        left(c, packets, size, packets); return 3;
    }
    return 0x82;
}
static volatile u32 *reg(u64 a) {
    if (a < USB || a >= USB + sizeof r) return (volatile u32 *)a;
    u32 k = (a - USB) / 4;
    if (a == RESET) r[k] = 1u << 31;
    if (a == PORT) {
        u32 was = r[k];
        if (was & 1 << 8) was_reset = 1, at = chosen = alt = filter = 0;
        r[k] = (was & (1 << 12 | 1 << 8)) | (was >> 12 & 1) | (was_reset && !(was & 1 << 8)) << 2;
    }
    for (u32 c = 0; c < 2; c++)
        if (a == USB + 0x508 + 0x20 * c && r[(0x500 + 0x20 * c) / 4] >> 31) {
            u32 what = played(c);
            r[k] = what;
            if (what) r[(0x500 + 0x20 * c) / 4] &= ~(1u << 31 | 1 << 30);
        }
    return &r[k];
}
static const char *again(void) {                    // as after a new start
    address = 0; packet = 8; pid_in = pid_out = DATA0; cable = -1; vendor = configuration = 0;
    polls = t_say = was_reset = 0;
    const char *wrong = net_on();
    hex(vendor, 4); put(':'); hex(product, 4); say(speed ? " slow" : " high speed"); say(", configuration "); number(configuration); say(cable == 1 ? ", up: " : cable ? ", unknown: " : ", down: ");
    say(wrong ? wrong : "ready"); put('\n');
    return wrong;
}
void main(void) {
    static const u32 sizes[] = { 60, 1514, 1024 };
    uart_on();
    if (!again()) {
        say("mac "); for (int i = 0; i < 6; i++) hex(mac[i], 2); put('\n');
        for (int f = 0; f < 3; f++) { for (u32 i = 0; i < sizes[f]; i++) a_frame[i] = i * 7 + sizes[f]; net_send(a_frame, sizes[f]); }
        u32 begin = micros();
        for (int got = 0; got < 2 && micros() - begin < 1000000; ) {
            u32 n = net_receive(), good = 1;
            if (!n) continue;
            for (u32 i = 0; i < n; i++) good &= frame_in[i] == (u8)(i * 7 + n);
            say("got "); number(n); say(good ? " whole\n" : " BROKEN\n"); got++;
        }
    }
    plugged = 0; again();
    only_own = 1; again();
    say("end\n");
}
"""
def like_realtek():                                         # (as expected, what it said), once as Realtek numbers its interfaces, once with another number
    base = os.path.join(work, "20-realtek"); said = []; clang = [tool("clang"), "--target=aarch64-none-elf", "-mcpu=cortex-a53", "-O2", "-ffreestanding", "-mgeneral-regs-only", "-mstrict-align", "-Wall", "-Wno-main-return-type", "-Wno-unused-function", "-I", here]
    open(base + ".c", "w").write(REALTEK)
    for talks in (0, 2):
        for source, o in ((base + ".c", ".o"), (os.path.join(here, "start.S"), ".start.o")): subprocess.run([*clang, f"-DTALKS={talks}", "-c", source, "-o", base + o], check=True)
        subprocess.run([tool("ld.lld"), "-T", os.path.join(here, "link.ld"), base + ".o", base + ".start.o", "-o", base + ".elf"], check=True)
        subprocess.run([tool("llvm-objcopy"), "-O", "binary", base + ".elf", base + ".img"], check=True)
        with Pi("20-realtek", base) as b: said.append(b.hears("end\n", 60))
    want = ("0bda:8153 high speed, configuration 2, up: ready\nmac 00e04c680001\nsent 60 whole\nsent 1514 whole\nsent 1024 whole\ngot 1024 whole\ngot 1514 whole\n"
            "0bda:8153 high speed, configuration 2, down: no link: is the LAN cable in at both ends?\n0bda:8153 high speed, configuration 0, unknown: no CDC Ethernet (ECM) configuration\nend\n")
    return said == [want, want], said[0] if said[0] != want else said[1]

def network(pi):
    pi.__exit__(); kernel = open(build("03-uart") + ".img", "rb").read(); tmp = os.path.join(work, "20-network.file")
    open(tmp, "wb").write(kernel + bytes((i * 7 + i // 251) & 255 for i in range(40000))); good = summed(tmp); wrong = bytearray(good); wrong[20000] ^= 1
    long = "/good-" + "0" * 40           # with it the request is a frame of 128 byte = 2 full packets: the adapter waits for one of 0 byte
    files = {long: ("200 OK", good, None), "/good": ("200 OK", good, None), "/flip": ("200 OK", bytes(wrong), None), "/huge": ("200 OK", b"x" * 100, 99999999), "/cut": ("200 OK", good[:5000], len(good))}
    texts = {}; done = []; asked_at = []; board_is = []; size = f"got {len(good)} byte"; crc = f"crc {zlib.crc32(good[:-4]):08x} ok"
    with web(files) as (port, asked), tempfile.TemporaryDirectory(dir="/tmp") as wire:
        def boot(path, last, bad=False, port=port):
            NET.update(url=f"http://10.0.2.2:{port}{path}", wire=wire if bad else "")
            try:
                with Pi("20-network", pi.base) as b:
                    ends = bad_wire(wire, done, asked_at) if bad else []
                    s = b.hears(last, 60); word = b.word(0x80000); board_is.append([b.word(0x3F980000 + r) for r in (0x008, 0x400, 0x024, 0x028, 0x100)]); [e.close() for e in ends]; return s, word
            finally: NET.update(url="", wire="")
        clean, at = boot(long, "Hello\n"); rough, at2 = boot("/good", "Hello\n", bad=True)
        for path in ("/flip", "/huge", "/cut", "/none"): texts[path] = boot(path, "started\n")[0]
        with socket.create_server(("127.0.0.1", 0)) as s: closed = s.getsockname()[1]
        texts["a closed port"] = boot("/good", "started\n", port=closed)[0]
        NET["hub"] = True
        try: texts["a hub"] = boot("/good", "started\n")[0]
        finally: NET["hub"] = False
    played, text = like_realtek()
    first = int.from_bytes(kernel[:4], "little"); again = lambda s: int(re.search(r"asked again (\d+)", s)[1]) if "asked again" in s else -1
    # QEMU 8.2 begins its MAC address with 40, later ones with the 52 that we ask for
    head = f"usb 0525:a4a2 full speed, ECM is configuration 1, link up\nmac 5?:54:00:12:34:56\nip 10.0.2.15 router 10.0.2.2\nGET http://10.0.2.2:{port}/good"
    # for a high speed device: DMA that waits for its writes, the clock of the PHY, and the FIFOs. QEMU itself works without them
    settings = board_is[0] == [0x30, 0, 1024, 1024 << 16 | 1024, 1024 << 16 | 2048]
    ok = (played and settings and "this is a hub" in texts["a hub"] and all(re.sub(r"mac (52|40):", "mac 5?:", s).startswith(head) and size in s and crc in s and s.endswith("Hello\n") for s in (clean, rough)) and at == at2 == first and again(clean) == 0 and again(rough) > 0 and len(done) == 6 and asked_at[2] - asked_at[1] > 1.9 and asked_at[3] - asked_at[2] > 3.9 and "refused" in texts["a closed port"]
          and "wrong sum, nothing" in texts["/flip"] and "too long" not in texts["/flip"] and "not as long" in texts["/huge"] and "not as long" in texts["/cut"] and "HTTP 404: no file" in texts["/none"] and "GET /good HTTP/1.0" in asked and f"GET {long} HTTP/1.0" in asked)
    short = lambda s: " / ".join(s.strip().split("\n")[4:])
    return ok, f"mac, ip 10.0.2.15; clean: {short(clean)}; bad wire ({', '.join(done)}): {short(rough)}; " + "; ".join(f"{p}: {short(s)}" for p, s in texts.items() if p != "a hub") + f"; a hub: {'named' if 'this is a hub' in texts['a hub'] else texts['a hub']!r}; {'' if settings else 'WRONG settings of the controller ' + str(board_is[0]) + '; '}a played RTL8153 at high speed: {'second configuration, waits for the link, NYET, damaged packets, frames of 1024' if played else repr(text)}"
SPLIT = r'''// A model of the controller, of a high speed hub at address 1 and of a low speed keyboard at its port 3 (address 2). Time is counted, not real
#include "pi.h"
static u32 now; static volatile u32 cells[1024];
static volatile u32 *reg(u64 a);
static u32 model_time(void) { return ++now; }
static void model_rest(u32 us) { now += us; }
#undef REG
#define REG(a) (*reg(a))
#define micros model_time
#define rest model_rest
static void print_char(char c) {}
#include "usb.h"
#define CELL(r) cells[((r) - USB) / 4]

static const char *broken;                          // the first rule that was not kept
static void rule(int kept, const char *what) { if (!kept && !broken) broken = what; }
enum { EMPTY, WAITING, OLD, R_ACK, R_NAK, R_DATA, R_ERR };
static struct { u32 state, at, what, len, pid, from, frame, fetched; u8 data[8]; } tt[2];       // the two places of the hub: for endpoint 0, for interrupts
static u32 starts, runs, cleared, no_room, naks, lose, skip, late, bad, keys;        // what happened, and what shall go wrong
static u8 ask[8], answer[18]; static u32 sent, device_pid, key_pid;

static void device(u32 k, u32 in, u32 pid) {        // the hub speaks to the keyboard
    tt[k].what = R_ACK; tt[k].len = 0; runs++;
    if (k) {
        tt[k].what = !keys ? R_NAK : bad ? (bad--, R_ERR) : R_DATA;
        if (tt[k].what != R_DATA) return;
        tt[k].len = 8; tt[k].pid = key_pid; for (int i = 0; i < 8; i++) tt[k].data[i] = i == 2 ? keys : 0;
        key_pid = 2 - key_pid; keys++;              // it has its receipt, from the hub
    } else if (pid == SETUP) { for (int i = 0; i < 8; i++) ask[i] = dma[i]; sent = 0; device_pid = DATA1; }
    else if (in && naks) { naks--; tt[k].what = R_NAK; }
    else if (in) {
        u32 left = ask[6] - sent; tt[k].what = R_DATA; tt[k].len = left < 8 ? left : 8; tt[k].pid = device_pid;
        for (u32 i = 0; i < tt[k].len; i++) tt[k].data[i] = answer[sent + i];
        sent += tt[k].len; device_pid = 2 - device_pid;
    }
}
static u32 transaction(u32 c, u32 split) {          // what HAPPENED says after it
    u32 size = CELL(SIZE), n = size & 0x7FFFF, pid = size >> 29 & 3, in = c >> 15 & 1, k = (c >> 18 & 3) == INTERRUPT;
    if (k) while ((now / 125 & 1) != (c >> 29 & 1)) now++;          // it waits for its microframe
    u32 micro = now / 125 & 7, frame = now / 1000;
    now += 5;
    if (!(split >> 31)) {                           // to the hub itself
        rule((c >> 22 & 127) == 1, "no split for the keyboard");
        if (pid == SETUP && dma[1] == 8) {          // CLEAR_TT_BUFFER, table 11-18
            rule(dma[0] == 0x23 && dma[2] == 2 << 4 && !(dma[3] & 0x7F) && dma[4] == 1 && !dma[5] && !dma[6], "CLEAR_TT_BUFFER");
            cleared |= 1 << (dma[3] >> 7); tt[0].state = EMPTY;
        }
        return DONE | ACKED;
    }
    rule((split & 0x7F) == 3 && (split >> 7 & 0x7F) == 1 && (split >> 14 & 3) == 3, "HCSPLT");
    rule(c >> 17 & 1 && (c >> 22 & 127) == 2, "low speed bit, address");
    if (!(split >> 16 & 1)) {                       // start split
        starts++;
        if (k) rule(micro != 6, "a start in microframe 6");
        if (!k && no_room) { no_room--; return NAKED; }
        if (!k && tt[k].state == WAITING) return ACKED;             // it has this one already
        device(k, in, pid); tt[k].state = WAITING; tt[k].from = micro; tt[k].frame = frame; tt[k].fetched = 8;
        tt[k].at = k ? micro + 2 + late : now + 300;
        return ACKED;
    }
    rule(in || !n, "data in a complete split");
    if (k) {                                        // the result can be fetched from the second microframe after the start on
        rule(tt[k].fetched != micro, "two in one microframe"); tt[k].fetched = micro;
        if (frame != tt[k].frame || micro < tt[k].at || micro > tt[k].from + 4 || tt[k].state != WAITING) return NOTYET;
    } else if (tt[k].state == EMPTY) return STALLED;
    else if ((int)(now - tt[k].at) < 0) return NOTYET;
    tt[k].state = OLD;
    if (lose && !(skip && skip--)) { lose--; return GARBLED; }
    if (tt[k].what == R_NAK) return NAKED;
    if (tt[k].what == R_ERR) return GARBLED;
    if (tt[k].what == R_ACK) return DONE | ACKED;
    if (tt[k].pid != pid) return 1 << 10;           // data toggle error
    for (u32 i = 0; i < tt[k].len; i++) dma[i] = tt[k].data[i];
    CELL(SIZE) = size - tt[k].len;
    return DONE | ACKED;
}
static volatile u32 *reg(u64 a) {                   // first what the last write has set going
    static volatile u32 other;
    now++;
    if (a < USB || a >= USB + 4096) { other = 0; return &other; }
    if (CELL(HAPPENED) == 0xFFFFFFFF) CELL(HAPPENED) = 0;
    u32 c = CELL(CHANNEL);
    if (c >> 31) { CELL(CHANNEL) = c & 0x7FFFFFFF; CELL(HAPPENED) = HALTED | transaction(c, CELL(SPLIT)); }
    CELL(FRAME) = now / 125 & 0x3FFF;
    return &CELL(a);
}
static void result(const char *what, int right) { say(what); say(broken ? " WRONG: " : right ? " ok\n" : " WRONG\n"); if (broken) { say(broken); say("\n"); } broken = 0; }

void main(void) {
    uart_on(); u8 got[18], now_[8]; int same;
    struct device *hub = &devices[0], *k = &devices[1];
    hub->used = 1; hub->kind = HUB; hub->speed = HIGH; hub->packet = 64;
    k->used = 1; k->kind = KEYBOARD; k->speed = LOW; k->packet = 8; k->tt_hub = 1; k->tt_port = 3; k->ep = 1; k->size = 8;
    for (int i = 0; i < 18; i++) answer[i] = i * 13 + 1;
    #define READ (same = request(k, 0x80, 6, 0x100, 0, got, 18) == 18, ({ for (int i = 0; i < 18; i++) same &= got[i] == answer[i]; }), same)
    same = READ; result("descriptor", same && runs == 5 && starts == 5);
    runs = 0; naks = 3; no_room = 2; same = READ; result("NAK, no room", same && runs == 8);
    int each = 1;                                   // the answer to a complete split is lost twice, in each of the five steps
    for (u32 step = 0; step < 5; step++) {
        for (int i = 0; i < 18; i++) got[i] = 0;
        runs = 0; skip = step; lose = 2;
        each &= READ; each &= runs == 5 && !lose;
    }
    result("lost answers", each);
    cleared = 0; lose = 1000; same = request(k, 0x80, 6, 0x100, 0, got, 18) < 0; lose = 0; result("given up, buffer cleared", same && cleared == 3);
    same = READ; result("and it works again", same);
    same = 1; for (int i = 0; i < 40; i++) { now += 37 * i; same &= poll(k, now_, 8) == NAK; } result("no key", same);
    same = 1; for (int i = 0; i < 40; i++) { now += 37 * i; keys = i + 4; late = i & 1; same &= poll(k, now_, 8) == 8 && now_[2] == i + 4; } result("keys", same);
    keys = 9; bad = 1; same = poll(k, now_, 8) == FAILED && poll(k, now_, 8) == 8 && now_[2] == 9; result("ERR, then the same key", same);
    lose = 1; same = poll(k, now_, 8) < 0 && poll(k, now_, 8) < 0 && poll(k, now_, 8) == 8; result("a lost report: one more is refused, then in step", same);
    say("end\n");
}
'''
def split():                                                # usb.h itself, with this model in place of the registers
    base = build("19-keyboard", [("19-keyboard.c", open(os.path.join(here, "19-keyboard.c"), encoding="utf-8").read(), SPLIT)])
    with Pi("03-uart", base) as pi: return pi.hears("end\n", 30).strip().split("\n")[:-1]
def usb_keyboard(pi):                                       # through a hub; unplugged and plugged in again, the hub too
    def until(what, limit=10):                              # all that came until these words
        end = time.time() + limit; s = ""
        while what not in s and time.time() < end: s += pi.says(.05)
        return s
    def press(*keys):
        for k in keys: pi.ask("sendkey " + k); time.sleep(.25)
    def plug(what, port, name): pi.ask(f"device_add {what},id={name},bus=usb-bus.0,port={port}")
    start = until("port 1.2 0627:0001 full speed keyboard\n"); seen = {}
    said = split(); seen["split transactions, in the model"] = len(said) == 9 and all(l.endswith(" ok") for l in said); model = f"; split transactions against a model: {len(said)} cases" + "".join(", " + l for l in said if not l.endswith(" ok"))
    press("shift-h", "e", "l", "l", "o", "spc", "shift-1", "shift-slash", "7", "x", "backspace", "ret"); one = pi.says(.5)
    seen["shift and symbols"] = one == "Hello !?7x\b \b\n"
    pi.ask("sendkey a 1200"); held = pi.says(2)             # held down: once, after half a second again and again
    seen["repeat"] = 8 <= len(held) <= 25 and set(held) == {"a"}
    pi.ask("device_del first"); seen["unplug"] = "port 1.2 gone" in until("port 1.2 gone")
    pi.m.settimeout(20)
    try: plug("usb-kbd", "1.2", "second")
    except TimeoutError:                                    # QEMU 8.2 stands still when something is plugged into a hub again; 11 does it
        wrong = [k for k, v in seen.items() if not v]; return not wrong, f"through a hub, typed {one!r}; 'a' held 1.2 s gave {len(held)}; unplugged; this QEMU stands still when it is plugged in again, so the rest is not tried" + model + (f"; NOT: {wrong}" if wrong else "")
    back = until("keyboard\n"); press("shift-a", "g", "a", "i", "n"); two = pi.says(.5)
    seen["plug again"] = "port 1.2 0627:0001 full speed keyboard" in back and two == "Again"
    for name in ("second", "mouse", "hub"): pi.ask("device_del " + name)
    seen["unplug the hub"] = "port 1 gone" in until("port 1 gone")
    plug("usb-hub", "1", "outer"); plug("usb-hub", "1.3", "inner"); plug("usb-kbd", "1.3.4", "third")        # now a hub behind a hub
    deep = until("port 1.3.4 0627:0001 full speed keyboard\n"); press("t", "w", "o", "shift-minus"); three = pi.says(.5)
    seen["hub behind hub"] = "port 1.3 0409:55aa full speed hub" in deep and three == "two_"
    seen["at the start"] = "port 1 0409:55aa full speed hub" in start and "not used" in start and "port 1.2 0627:0001 full speed keyboard" in start
    wrong = [k for k, v in seen.items() if not v]
    return not wrong, f"through a hub, typed {one!r}; 'a' held 1.2 s gave {len(held)}; after unplug and plug {two!r}; behind two hubs {three!r}" + model + (f"; NOT: {wrong}" if wrong else "")
def tree(pi):                                               # in a file of its own: three cards and many commands
    sys.path.insert(0, here); import tree_proof; return tree_proof.proof(sys.modules[__name__], pi)
PROOFS = {"01-kernel": kernel, "02-gpio": gpio, "03-uart": uart, "04-framebuffer": framebuffer, "05-console": console, "06-keyboard": keyboard, "07-shell": shell, "08-sdcard": sdcard, "09-fat32": fat32, "10-files": files, "10-tree": tree, "11-level": level,
          "12-bootloader": bootloader, "13-menu": menu, "13-reset": reset, "14-interrupt": interrupt, "15-scheduler": scheduler, "16-mmu": mmu, "17-syscall": syscall, "18-i2c": i2c, "18-spi": spi, "19-usb": usb, "19-keyboard": usb_keyboard,
          "20-network": network, "21-egg": egg}

def prove(which):
    bad = 0; print("in the emulator, QEMU raspi3ap:")
    for name in [p for w in which for p in programs(w)] or sorted(PROOFS):
        base = build(name)
        try:
            with Pi(name, base, card_for(name) if name in CARDS else None) as pi: ok, text = PROOFS[name](pi)
        except Missing as e: print(f"skip  {name:<15} not in this emulator: {e}", flush=True); continue
        bad += not ok; print(f"{'ok   ' if ok else 'WRONG'} {name:<15} {os.path.getsize(base + '.img'):>6} byte   {text}", flush=True)
    return bad

# ---- for the real board

FIRMWARE = ["bootcode.bin", "start.elf", "fixup.dat", "LICENCE.broadcom"]        # of Raspberry Pi Ltd., unchanged, only for use with a Raspberry Pi
FROM = "https://raw.githubusercontent.com/raspberrypi/firmware/0641c5bf25d185d5bf25d8dcafd1da6dc8fdbf68/boot/"
def card_files(name):                                       # what the program looks for on its card
    if name == "09-fat32": return {"HELLO.TXT": b"hello from outside\n", "LONG.TXT": LONG}
    if name == "13-menu": return {f"KERNEL{k}.IMG": summed(build(n) + ".img") for k, n in (("A", "03-uart"), ("B", "13-works"))}
    return {}
def real_card(name):
    to = os.path.join(work, "card-" + name); os.makedirs(to, exist_ok=True)
    for f in FIRMWARE:
        if not os.path.exists(os.path.join(work, f)): urllib.request.urlretrieve(FROM + f, os.path.join(work, f + ".new")); os.rename(os.path.join(work, f + ".new"), os.path.join(work, f))
        shutil.copy(os.path.join(work, f), to)
    shutil.copy(os.path.join(here, "config.txt"), to); shutil.copy(build(name) + ".img", os.path.join(to, "kernel8.img"))
    for more, data in {**card_files(name), **(user_programs() if name == "21-egg" else {})}.items(): open(os.path.join(to, more), "wb").write(data)
    return f"{to}\nCopy these {len(os.listdir(to))} files onto an SD card with one FAT32 partition. Serial line: GPIO 14 and 15, 115200 baud, 3.3 V. Nobody has started {name} from an SD card on a real board yet: please tell us what your board shows."

# ---- for the real board without writing a card: a boot loader gets the kernel over the network

WRITES = {"08-sdcard": "block 9", "10-files": "files, and the block of free clusters,", "10-tree": "files, folders, and the block of free clusters,", "13-menu": "block 1", "13-reset": "block 1", "21-egg": "files, and the block of free clusters,"}
def lan(name, system=None, watchdog="on"):
    system = system or name
    if not re.fullmatch(r"[A-Za-z0-9_-][A-Za-z0-9_.-]{0,23}", system) or watchdog not in ("on", "off"): sys.exit("pi.py lan N [NAME] [off]: a name of letters, digits, - _ . up to 24")
    kernel = open(build(name) + ".img", "rb").read(); kernel += bytes(max(0, 64 - len(kernel)))          # the loader takes nothing under 64 byte
    to = os.path.join(work, "lan-" + name, system); os.makedirs(to, exist_ok=True)
    open(os.path.join(to, "kernel"), "wb").write(kernel)
    open(os.path.join(to, "plan"), "w").write(f"net-boot-pi 1\nsystem {system}\nkind bare-metal\nwatchdog {watchdog}\nkernel {len(kernel)} {hashlib.sha256(kernel).hexdigest()}\n")
    after = "After 15 s the watchdog brings the loader back." if watchdog == "on" else "No watchdog: only the power switch brings the loader back."
    warn = f"\nCARE: {name} writes {WRITES[name]} to the SD card that is in the board, also when that is the card of the loader." if name in WRITES else ""
    return f"{to}\nkernel and plan, NOT signed. NAME has to be the one in boot.txt. A loader with a key in boot.txt needs tools/pack.py to sign it. {after}{warn}"

def thai(pi):                                               # every cell of 10 x 22 pixels on the screen is compared with the font
    font, forms = {}, {}
    for l in open(os.path.join(here, "thai-font.h"), encoding="utf-8"):
        if not l.startswith("    {0x"): continue
        rows, label = l.split("},  // "); code = int(label[2:6], 16); r = tuple(int(v, 16) for v in re.findall(r"0x(\w{3})", rows))
        if "." in label[7:] and len(label.split()) == 3: forms[chr(code) + "-"] = r             # ญ- is ญ without its foot
        elif "not a character" not in label: font[chr(code)] = r
    letters = [chr(c) for c in (*range(0x0E01, 0x0E3B), *range(0x0E3F, 0x0E5C))]
    if not all(any(font[c]) for c in letters) or len({font[c] for c in letters}) != len(letters): return False, "thai-font.h: a Thai glyph is empty, or two are the same"
    blank = (0,) * 22
    def cell(spec):                                         # "ป ี<2 ่<2": the letter, then marks. <2: two pixels to the left; v: 5 down
        first, *marks = spec.split("|"); rows = list(forms[first] if first in forms else font[first])
        for m in marks:
            g = re.match(r"(.)(?:<(\d))?(v?)", m); down = 5 if g[3] else 0
            for j in range(down, 22): rows[j] |= font[g[1]][j - down] >> int(g[2] or 0)
        return tuple(rows)
    def line(*parts): return [c for p in parts for c in ([cell(x) for x in p] if isinstance(p, list) else [font[x] for x in p])]     # text, or [cells with marks]
    def screen():
        w, h, px = pi.picture(); white = [[px[(y * w + x) * 3:][:3] == b"\xff\xff\xff" for x in range(w)] for y in range(462)]
        return [[tuple(sum(white[r * 22 + j][c * 10 + i] << i for i in range(10)) for j in range(22)) for c in range(64)] for r in range(21)]
    def full(rows): return [r + [blank] * (64 - len(r)) for r in rows] + [[blank] * 64] * (21 - len(rows))
    wrong = []
    def expect(what, rows, first=0, limit=20):               # these rows, from row "first" on; from row 0 also: nothing else
        want = full(rows) if first == 0 else [r + [blank] * (64 - len(r)) for r in rows]; end = time.time() + limit
        while True:
            got = screen()[first:first + len(want)]
            if got == want: return
            if time.time() > end: break
        r, c = next((r, c) for r in range(len(want)) for c in range(64) if got[r][c] != want[r][c]); wrong.append(f"{what}: row {first + r}, column {c}")
    def types(b):                                           # not faster than the kernel draws: the FIFO holds 16 byte, what comes on top is lost
        b = b if isinstance(b, bytes) else b.encode()
        for i in range(0, len(b), 6): pi.p.stdin.write(b[i:i + 6]); pi.p.stdin.flush(); time.sleep(.05)

    words = "ปี่ ฟ้า ญู ฐุ น้ำ กี่ ที่ ผู้ ใหญ่ เป็น ก็"
    drawn = line(["ป|ี<2|่<2", " ", "ฟ|้<2v"], "า ", ["ญ-|ู", " ", "ฐ-|ุ", " ", "น|ํ|้"], "า ", ["ก|ี|่", " ", "ท|ี|่", " ", "ผ|ู|้v"], " ใ", ["ห", "ญ|่v"], " เ", ["ป|็<2"], "น ", ["ก|็"])
    expect("the words at the start", [drawn], first=1)
    bad = "\ufffd"
    expect("broken bytes in the program", [line("broken bytes: " + bad + " " + bad * 2 + " " + bad + "! " + bad * 3 + " " + bad + ".")], first=7)
    def command(what, typed, shown_as_typed, answer):       # after "clear": the command, its answer, the next prompt
        types("clear\r"); expect("clear", [line("> ")]); types(typed); expect(what, [line("> echo ") + shown_as_typed, answer, line("> ")])
    command("echo of the words", f"echo {words}\r", drawn, drawn)
    s = line("ส", ["ว|ั"], "ส", ["ด|ี"]); command("echo สวัสดี", "echo สวัสดี\r", s, s)
    s = line(["น|ํ|้"], "า ", ["ค|ํ|่"], "า ", ["ส|ิ<2"], "ท", ["ธ|ิ|์"]); command("SARA AM, also typed before the tone", "echo นำ้ ค่ำ สิทธิ์\r", s, s)
    s = line(["ท|ี"], " ", ["น|้v"], " ก ", ["ป|่<2v"], " ด"); command("backspace", "echo ที่\x7f น้ำ\x7f กุ\x7f ป่า\x7f ดีx\x7f\x7f\r", s, s)
    s = line("a" + bad + bad + "b" + bad * 2 + "c" + bad); command("broken bytes typed", b"echo a\xff\xe0\xb8b\xc0\xafc\xe0\r", s, s)
    s = line([" |่v", " |ั"], "a", [" |ุ"], " เ", [" |้v", "ก|ิ", " |ี"]); command("marks without a consonant", "echo ่ัaุ เ้กิี\r", s, s)
    k = "ก" * 63
    types("clear\r"); expect("clear", [line("> ")]); types(f"echo {k[:56]}ปี่ข\r")          # ป is in the last column, its marks are typed there
    expect("the edge", [line("> echo " + k[:56], ["ป|ี<2|่<2"]), line("ข"), line(k[:56], ["ป|ี<2|่<2"], "ข"), line("> ")])
    types("clear\r"); expect("clear", [line("> ")]); types(f"echo {k[:57]}น้ำ")           # no room for SARA AA: the consonant goes with it
    expect("SARA AM at the edge", [line("> echo " + k[:57]), line(["น|ํ|้"], "า")])
    types("\x7f" * 3); expect("backspace back over the edge", [line("> echo " + k[:57])])
    types("\r"); expect("the answer after it", [line("> echo " + k[:57]), line(k[:57]), line("> ")])
    types("clear\r" + "x\r" * 10); help_ = line("? try echo, clear")
    expect("all 21 rows used", [line("> x"), help_] * 10 + [line("> ")])
    types(f"echo {k[:57]}ปู่"); expect("the line goes over the last row", [help_] + [line("> x"), help_] * 9 + [line("> echo " + k[:57]), line(["ป|ู|่<2v"])])
    types("\x7f" * 4 + "ญู\r"); s = line(k[:56], ["ญ-|ู"])                   # back over the edge after a scroll, type again, Enter
    expect("backspace after the screen moved", [line("> echo ") + s, s, line("> ")], first=18)
    return not wrong, "; ".join(wrong) or "Thai words, marks above and below, SARA AM, backspace, broken bytes, the edge and scrolling: every cell as expected"
PROOFS["05-thai"] = thai

CHECK = ["usb-hub,id=hub,port=1", "usb-mouse,port=1.1", "usb-kbd,port=1.2"]                    # what is plugged in for 00
def check(pi):                                              # 00: everything in order; then parts that are missing or broken, which have to say so
    name, base, card = "00-check", pi.base, os.path.join(work, "00-check.card"); plugged = CHECK[:]; wrong = []; pi.__exit__()
    def report(base=base, card=None, usb=(), see=None):     # the lines of the serial line, by name: ("OK", the words)
        CHECK[:] = usb
        try:
            with Pi(name, base, card) as b:
                s = b.hears("issues/1\n", 90); see and see(b, s)
        finally: CHECK[:] = plugged
        return {l[:7].strip(): (l[7:11].strip(), l[11:]) for l in s.split("\n") if l[7:]}
    def expect(what, said, **lines):                        # part1="NOT type ee": how these lines have to begin. All the others: OK
        wrong.extend(f"{what}: it ended before the line {k}" for k in whole if not k.startswith("1") and k not in said)       # a part that stops all the rest
        for k, (how, words) in said.items():
            want = lines.pop(k, None); have = f"{how} {words}"
            if want is None and how == "NOT" and not (k in ("power", "speed") and "does not say" in words) or want and not have.startswith(want): wrong.append(f"{what}: {k} {have}")
        wrong.extend(f"{what}: no line {k}" for k in lines)
    squares = lambda b: [(lambda w, h, px: tuple(px[(146 * w + x) * 3:][:3]))(*b.picture()) for x in (132, 292, 452)]
    RED, GREEN, BLUE = (0xD0, 0, 0), (0, 0x80, 0), (0, 0, 0xD0)
    def same(b, s):                                         # letters of 16 x 16 pixels, read back off the picture: what stands on the serial line, nothing else
        font = {tuple(int(v, 16) for v in re.findall(r"0x(\w\w)", l)): chr(32 + k) for k, l in enumerate(l for l in open(os.path.join(here, "font.h")) if l.startswith("    {"))}
        def screen():
            w, h, px = b.picture(); ink = lambda x, y: px[(y * w + x) * 3:][:3] != b"\x10\x24\x3c"
            return [("".join(font.get(tuple(sum(ink(16 + c * 16 + x * 2, 9 + r * 18 + y * 2) << x for x in range(8)) for y in range(8)), "?") for c in range(43))).rstrip() for r in range(29)]
        rows = [l for l in screen() if l and not l.startswith("colour") and l.count("?") < 20]; lines = [l.rstrip() for l in s.strip().split("\n") if not l.startswith("colour")]; time_ = lambda ls: [re.sub(r"\d+ s since", "N s since", l) for l in ls]
        if time_(rows) != time_(lines): wrong.append(f"the screen does not say what the serial line says: {[(a, c) for a, c in zip(time_(rows), time_(lines)) if a != c][:2] or (len(rows), len(lines))}")
        if squares(b) != [RED, GREEN, BLUE]: wrong.append(f"squares {squares(b)}")
        now = lambda: next(l for l in screen() if l.startswith("time ")); one, end = now(), time.time() + 20
        while now() == one and time.time() < end: time.sleep(.5)
        if now() == one: wrong.append("the seconds stand still")
    hashed = lambda: hashlib.sha256(open(card, "rb").read()).hexdigest(); before = hashed()
    whole = report(card=card, usb=plugged, see=same)
    expect("all there", whole, start="OK EL2, now EL1, at 80000", board="OK 9020e0 Pi 3 A+ 1.0", memory="OK 448 MB", card="OK SD", block0="OK ends with 55 aa", part1="OK type 0c, 511 MB at 2048", FAT32="OK name COURSE", usb="OK 3 devices",
           **{"1": " 0409:55aa class 09 full hub", "1.1": " 0627:0001 class 03 full mouse", "1.2": " 0627:0001 class 03 full kbd"})
    writes = lambda b: bool(re.search(r"0x(18|19|1a|1b|1c|1d|20|21|26)(?!000000)[0-3][0-9ab]00[0-3][0-9a-f]\b", subprocess.check_output([tool("llvm-objdump"), "-d", b + ".elf"], text=True)))      # CMD24 to 29, 32, 33, 38, as sd.h gives them: they write, protect or erase. The other program shows that this look finds one
    if hashed() != before or writes(base) or not writes(build("08-sdcard")): wrong.append("it can write to the card")
    unread = dict(block0="NOT not read", part1="NOT not read", FAT32="NOT not read")
    expect("no card, nothing at the USB", report(), card="NOT no card or no answer", usb="OK nothing is plugged in", **unread)
    def other(change):                                      # the first blocks of a card with something else in them
        to = card + ".other"
        with open(card, "rb") as f: head = bytearray(f.read(1 << 21))
        change(head)
        with open(to, "wb") as f: f.write(head); f.truncate(1 << 29)
        return to
    def put(at, b): return lambda head: head.__setitem__(slice(at, at + len(b)), b)
    expect("no signature", report(card=other(put(510, b"\0\0"))), block0="NOT ends with 00 00, not 55 aa", part1="NOT not read", FAT32="NOT not read")
    expect("GPT", report(card=other(put(450, b"\xee"))), part1="NOT type ee: GPT, we need MBR", FAT32="NOT not read")
    expect("an empty partition", report(card=other(put(1 << 20, bytes(512)))), FAT32="NOT its first block is not right")
    def changed(**files):                                   # the same program, built from a copy with other words in it
        global here, work
        was = here, work; to = os.path.join(work, "00-broken"); os.makedirs(to, exist_ok=True)
        for f in os.listdir(here):
            if f.endswith((".h", ".inc", ".ld", ".S")) or f == name + ".c": shutil.copy(os.path.join(here, f), to)
        for f, words in files.items():
            f = os.path.join(to, {"check": name + ".c"}.get(f, f + ".h")); text = open(f, encoding="utf-8").read()
            for old, new in words:
                if old not in text: raise SystemExit(f"00-check: its proof looks for {old!r} in {os.path.basename(f)}")
                text = text.replace(old, new)
            open(f, "w", encoding="utf-8").write(text)
        try: here = work = to; return build(name)
        finally: here, work = was
    short = [("run(usb_part, 25000)", "run(usb_part, 3000)"), ("run(card_part, 5000)", "run(card_part, 2000)")]; silent = "NOT the firmware is silent"; nowhere = "0x01000000"             # RAM, where nobody answers
    expect("a firmware that is silent", report(changed(pi=[("MAILBOX = 0x3F00B880", "MAILBOX = " + nowhere)]), card), board=silent, memory=silent, clock=silent, screen=silent, heat=silent, power=silent, speed="NOT the firmware", usb="NOT nothing that answers", **{"": "NOT no power for USB"})
    expect("controllers that are silent", report(changed(pi=[("EMMC = 0x3F300000", "EMMC = " + nowhere), ("USB = 0x3F980000", "USB = 0x01100000")], check=short), card), card="NOT no card or no answer", usb="NOT not finished", **{"": "NOT the USB controller does not answer"}, **unread)
    expect("controllers that are not there", report(changed(pi=[("EMMC = 0x3F300000", "EMMC = 0x80000000"), ("USB = 0x3F980000", "USB = 0x80000000")]), card), card="NOT fault 37 at 800000", usb="NOT fault 37 at 800000", **unread)
    lies = "if (tag == 0x30046) { got[0] = 0x50005; return 1; } if (tag == 0x30006) got[1] = 85000; if (tag == 0x10002) got[0] = 0xa01041; return ok;"
    expect("a bad day", report(changed(pi=[("REG(0x3F003004)", f"REG({nowhere})")], check=[*short, ("got[1] = m[6]; return ok;", "got[1] = m[6]; " + lies)]), card), timer="NOT the system timer stands", card="NOT no card or no answer", usb="NOT not finished", heat="NOT 85.0 C, too hot", power="NOT 5 V too low now, 50005", speed="NOT the ARM is slowed down now", board="NOT a01041 is no Pi 3 we know", **unread)
    expect("a B whose hub is silent", report(changed(check=[("got[1] = m[6]; return ok;", "got[1] = m[6]; if (tag == 0x10002) got[0] = 0xa020d3; return ok;")]), card), board="OK a020d3 Pi 3 B+ 1.3", usb="NOT not even the hub of this board")
    expect("a card that does not send a block", report(changed(check=[("sd_read(0, shelf);", "sd_read(1 << 22, shelf);")]), card), block0="NOT the card does not send it", part1="NOT not read", FAT32="NOT not read")        # it has no such block: CMD17 ends with an error
    hurt = report(changed(check=[("static void power_lines(void) {", "static void power_lines(void) { (void)REG(0x80000000);")]), card)
    if hurt.get("fault", ("",))[0] != "NOT" or "class 37 at 80000000" not in hurt["fault"][1]: wrong.append(f"a fault in the report itself: {hurt.get('fault')}")
    seen = []; turned = [("ask[6] = ask[11] = TALL;", "ask[6] = ask[11] = TALL; ask[19] = 1;")]
    expect("no interrupts, colours turned", report(changed(irq=[("REG(0x40000040) = 1 << 1;", "")], check=turned), card, see=lambda b, s: seen.extend(squares(b))), ticks="NOT no timer interrupt", card="NOT not tried without a timer", usb="NOT not tried without a timer", screen="NOT", **unread)
    if seen != [BLUE, GREEN, RED]: wrong.append(f"turned colours are shown as {seen}")
    return not wrong, "; ".join(wrong) or f"{len(whole)} lines, the same on the screen and on the serial line; card: {whole['card'][1]}, {whole['FAT32'][1]}; not one byte of the card changed; 12 times something was missing or broken, and each time its line said NOT with the reason; the lines after it came, too, except after a fault in the report itself"
PROOFS["00-check"] = check

if __name__ == "__main__":
    what, *rest = sys.argv[1:] or ["help"]
    if what == "prove": sys.exit(bool(prove(rest)))
    elif what == "run" and rest:
        name = programs(rest[0])[0]; base = build(name); shown = "screen" in rest; card = os.path.join(work, name + ".card") if name in CARDS else None
        if card and not os.path.exists(card): card_for(name)                                                                                    # it stays, so what you write stays
        print(f"{name}, {os.path.getsize(base + '.img')} byte, in the emulator. Stop: Ctrl-A, then X", flush=True); line = ["-serial", "mon:stdio", *([] if shown else ["-display", "none"])]
        if name == "20-network":                                # it wants a server: this one hands out program 03, with its sum
            with web({"/kernel.img": ("200 OK", summed(build("03-uart") + ".img"), None)}) as (port, _):
                NET["url"] = f"http://10.0.2.2:{port}/kernel.img"; sys.exit(subprocess.call([*board(name, base), *line]))
        q = [*board(name, base, card), *line]; os.execv(q[0], q)
    elif what == "card" and rest: print(real_card(programs(rest[0])[0]))
    elif what == "lan" and rest: print(lan(programs(rest[0])[0], *[r for r in rest[1:] if r != "off"][:1], watchdog="off" if "off" in rest[1:] else "on"))
    elif what == "dis" and rest: subprocess.run([tool("llvm-objdump"), "-d", build(programs(rest[0])[0]) + ".elf"], check=True)
    else: print(__doc__)
