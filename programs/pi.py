#!/usr/bin/env python3
"""pi.py prove [14 16 ...]  builds the small programs and talks to each in the emulated Raspberry Pi 3 A+ (QEMU raspi3ap)
pi.py run 06 [screen]    one program; this terminal is its serial line (stop: Ctrl-A, then X); "screen" opens its monitor in a window
pi.py card 07            a folder with everything an SD card for the real board needs
pi.py dis 01             its instructions
Needs: Mac: brew install qemu llvm lld    Ubuntu, Debian: apt install qemu-system-arm clang lld llvm dosfstools mtools
QEMU=/path/to/qemu-system-aarch64 takes another emulator. What passes here passes in the emulator, not on a board."""
import contextlib, glob, os, re, shutil, socket, struct, subprocess, sys, tempfile, threading, time, urllib.request, zlib

here = os.path.dirname(os.path.abspath(__file__)); work = os.path.join(here, ".work"); os.makedirs(work, exist_ok=True)
HELPERS = {"13-works"}                                      # programs that only another one starts
HIGH = {"13-menu", "20-network"}                            # bootloaders: they move to HOME, the kernel they load takes their place
NET = {"url": "", "wire": ""}                               # for 20: the boot file that DHCP names; a folder for the sockets of the wire
MAC = sys.platform == "darwin"
class Missing(Exception): pass                              # something that this emulator does not have

def tool(name):
    if name.startswith("qemu") and os.environ.get("QEMU"): return os.environ["QEMU"]
    for d in [p for b in ("/opt/homebrew", "/usr/local") for p in (f"{b}/opt/llvm/bin", *sorted(glob.glob(f"{b}/opt/lld*/bin"), reverse=True))]:
        if os.path.exists(f"{d}/{name}"): return f"{d}/{name}"
    return shutil.which(name) or next(iter(sorted(glob.glob(f"/usr/lib/llvm-*/bin/{name}"), reverse=True)), None) or sys.exit(f"{name} is not here. {'brew install qemu llvm lld' if MAC else 'apt install qemu-system-arm clang lld llvm dosfstools mtools'}")

ALL = [f.rsplit(".", 1)[0] for f in sorted(os.listdir(here)) if re.match(r"\d\d-[a-z0-9]+\.[cS]$", f)]
def programs(which):                                        # "6", "06" or "06-keyboard"; 18 is two programs
    n = f"{int(which):02d}" if which.isdigit() else which
    return [p for p in ALL if (p == n or p.startswith(n + "-")) and p not in HELPERS] or sys.exit(f"no program {which}. There are: " + ", ".join(p for p in ALL if p not in HELPERS))

def build(name):
    if name == "12-bootloader": build("03-uart")            # the kernel that it carries
    base = os.path.join(work, name); source = next(name + e for e in (".c", ".S") if os.path.exists(os.path.join(here, name + e))); parts = [source] + ["start.S"] * source.endswith(".c"); script = open(os.path.join(here, "link.ld")).read()
    if name in HIGH: script = script.replace("0x80000;", "0x1000000;")     # it runs there, see HOME in boot.h and start.S
    open(base + ".ld", "w").write(script)
    for p in parts:
        subprocess.run([tool("clang"), "--target=aarch64-none-elf", "-mcpu=cortex-a53", "-O2", "-ffreestanding", "-mgeneral-regs-only", "-mstrict-align", "-Wall", "-Wno-main-return-type", "-Wno-unused-function",
                        *(["-DHOME"] if name in HIGH and p == "start.S" else []), "-I", here, "-I", work, "-c", os.path.join(here, p), "-o", f"{base}.{p}.o"], check=True)
    subprocess.run([tool("ld.lld"), "-T", base + ".ld", *[f"{base}.{p}.o" for p in parts], "-o", base + ".elf"], check=True)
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
    finally: sh("diskutil", "eject", disk)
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

LONG = b"".join(b"line %04d of a file that is longer than one cluster\n" % n for n in range(200))[:6000]
def card_for(name):
    p = os.path.join(work, name + ".card")
    if name == "13-menu":                                   # three cards: b hangs, b works, b has one wrong bit
        a, hangs, works = (summed(build(n) + ".img") for n in ("03-uart", "01-kernel", "13-works")); wrong = bytearray(works); wrong[100] ^= 1
        for more, b in (("-works", works), ("-wrong", wrong), ("", hangs)): make_card(os.path.join(work, name + more + ".card"), {"KERNELA.IMG": a, "KERNELB.IMG": b})
        return p
    return make_card(p, {"HELLO.TXT": b"hello from outside\n", "LONG.TXT": LONG})

def board(name, base, card=None):                           # what is plugged into the emulated board
    more = ["-drive", f"file={card},if=sd,format=raw"] if card else []
    if name == "18-i2c": more = ["-device", "tmp105,id=heat,bus=i2c-bus.1,address=0x48"]
    if name == "18-spi": more = ["-device", "w25q80bl,bus=spi"]
    if name == "19-usb": more = ["-device", "usb-kbd,bus=usb-bus.0,port=1"]
    if name == "20-network":                                # a USB LAN adapter, and behind it a network that QEMU plays
        more = ["-device", "usb-net,netdev=n,bus=usb-bus.0,port=1,mac=52:54:00:12:34:56", "-netdev", "user,id=n" + (f",bootfile={NET['url']}" if NET["url"] else "")]
        if NET["wire"]:                                     # every frame for the board goes out through one socket and comes back through another
            for end in ("out", "back"): more += ["-chardev", f"socket,id={end},path={NET['wire']}/{end},server=on,wait=off"]
            more += ["-object", "filter-redirector,id=f1,netdev=n,queue=tx,outdev=out", "-object", "filter-redirector,id=f2,netdev=n,queue=tx,indev=back"]
    if name == "11-level": more = ["-device", f"loader,addr={symbol(base, 'nothing'):#x},data=0xDEADBEEF,data-len=4"]      # rubbish in .bss, as after a warm start
    return [tool("qemu-system-aarch64"), "-M", "raspi3ap", *more, "-kernel", base + ".img"]
CARDS = {"08-sdcard", "09-fat32", "10-files", "13-menu"}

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
        self.m.settimeout(5); self.until()
    def __enter__(self): return self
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
        at = lambda x, y: px[(y * w + x) * 3:][:3] == b"\xff\xff\xff"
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
    return (w, h) == (640, 480) and at(320, 240) == (255, 255, 255) and at(5, 5) == (0x20, 0x60, 0xC0), f"answer {code:#x}, base {first:#x}, pitch {pitch}, picture {w} x {h}, 0x2060C0 is shown as rgb{at(5, 5)}"
def console(pi):
    s = pi.shows("ready"); want = [f"line {n}" for n in range(45, 101)] + ["0123456789" * 8, "0123456789", "ready"]
    return s[-len(want):] == want or s[:len(want)] == want, f"{len(s)} rows, the first says {s[0]!r}, the last {s[-1]!r}, a long line goes on in the next row"
def keyboard(pi): time.sleep(.5); pi.types("cat"); s = pi.hears("cat"); return s == "cat", f"typed 'cat', came back: {s!r}"
def shell(pi):
    pi.shows(">"); pi.types("help\recxo\x7f\x7fho hi there\rcaat\r"); s = [l for l in pi.shows("try") if l]
    ok = s == ["OS v1", "> help", "help, clear, echo", "> echo hi there", "hi there", "> caat", "caat? try help", ">"]; pi.types("clear\r"); time.sleep(.7); after = [l for l in pi.screen() if l]
    return ok and after == [">"], " / ".join(s[:5]) + f" / after clear: {after}"
def sdcard(pi):
    s = pi.hears("\n").strip(); block = open(os.path.join(work, "08-sdcard.card"), "rb").read(512 * 10)[-512:]; same = block == bytes(i * 7 & 255 for i in range(512))
    return s == "CMD8 1aa end 55aa type 0c block 9 wrong 000" and same, s + (", and this computer finds the block in the image" if same else ", but the image does not have it")
def fat32(pi):
    s = pi.hears("sum  ... \n"); l = s.strip().split("\n"); return "HELLO   TXT" in s and f"size {len(LONG):06x}" in s and s.endswith(f"end, sum {sum(LONG):08x}\n") and l[-1].count(">") == 2, " / ".join(l)
def files(pi):
    card = os.path.join(work, "10-files.card"); pi.shows(">"); pi.types("write note.txt kept on the card\r"); one = pi.shows("written"); pi.types("ls\r"); listed = pi.shows("NOTE    TXT"); pi.__exit__()
    with Pi("10-files", pi.base, card) as again: again.shows(">"); again.types("cat note.txt\r"); two = again.shows("kept on")
    clean, text = judge(card, "NOTE.TXT"); return "written" in one and "NOTE    TXT 17" in listed and "kept on the card" in two and text == "kept on the card\n" and clean, f"after power off and on: {[l for l in two if 'kept' in l]}; this computer reads {text!r}, its fsck says {'clean' if clean else 'NOT clean'}"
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

def bad_wire(folder, done):                                 # a bad network between QEMU and the board: it loses, turns round and damages frames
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
                    offers += 1
                    if offers == 1: done.append("lost a DHCP offer"); continue
                if ip and f[23] == 6 and int.from_bytes(f[16:18], "big") > 40:       # TCP with data
                    data += 1
                    if data == 3: done.append("lost a segment"); continue
                    if data == 6: held = f; continue
                    if data == 9: done.append("damaged a segment"); f = f[:-1] + bytes([f[-1] ^ 1])
                    if data == 12:                          # two frames that lie about their length, then the true one
                        done.append("sent wrong lengths"); send(lying(f)); send(f[:60])
                send(f)
                if held and data > 6: done.append("turned two segments round"); send(held); held = None
    threading.Thread(target=work, daemon=True).start()
    return ends

def network(pi):
    pi.__exit__(); kernel = open(build("03-uart") + ".img", "rb").read(); tmp = os.path.join(work, "20-network.file")
    open(tmp, "wb").write(kernel + bytes((i * 7 + i // 251) & 255 for i in range(40000))); good = summed(tmp); wrong = bytearray(good); wrong[20000] ^= 1
    files = {"/good": ("200 OK", good, None), "/flip": ("200 OK", bytes(wrong), None), "/huge": ("200 OK", b"x" * 100, 99999999), "/cut": ("200 OK", good[:5000], len(good))}
    texts = {}; done = []; size = f"got {len(good)} byte"; crc = f"crc {zlib.crc32(good[:-4]):08x} ok"
    with web(files) as (port, asked), tempfile.TemporaryDirectory(dir="/tmp") as wire:
        def boot(path, last, bad=False):
            NET.update(url=f"http://10.0.2.2:{port}{path}", wire=wire if bad else "")
            try:
                with Pi("20-network", pi.base) as b:
                    ends = bad_wire(wire, done) if bad else []
                    s = b.hears(last, 60); word = b.word(0x80000); [e.close() for e in ends]; return s, word
            finally: NET.update(url="", wire="")
        clean, at = boot("/good", "Hello\n"); rough, at2 = boot("/good", "Hello\n", bad=True)
        for path in ("/flip", "/huge", "/cut", "/none"): texts[path] = boot(path, "started\n")[0]
    first = int.from_bytes(kernel[:4], "little"); again = lambda s: int(re.search(r"asked again (\d+)", s)[1]) if "asked again" in s else -1
    head = f"mac 52:54:00:12:34:56\nip 10.0.2.15 router 10.0.2.2\nGET http://10.0.2.2:{port}/good\n"
    ok = (all(s.startswith(head) and size in s and crc in s and s.endswith("Hello\n") for s in (clean, rough)) and at == at2 == first and again(clean) == 0 and again(rough) > 0 and len(done) == 5
          and "wrong sum, nothing" in texts["/flip"] and "too long" not in texts["/flip"] and "not as long" in texts["/huge"] and "not as long" in texts["/cut"] and "HTTP 404: no file" in texts["/none"] and "GET /good HTTP/1.0" in asked)
    short = lambda s: " / ".join(s.strip().split("\n")[3:])
    return ok, f"mac, ip 10.0.2.15; clean: {short(clean)}; bad wire ({', '.join(done)}): {short(rough)}; " + "; ".join(f"{p}: {short(s)}" for p, s in texts.items())
PROOFS = {"01-kernel": kernel, "02-gpio": gpio, "03-uart": uart, "04-framebuffer": framebuffer, "05-console": console, "06-keyboard": keyboard, "07-shell": shell, "08-sdcard": sdcard, "09-fat32": fat32, "10-files": files, "11-level": level,
          "12-bootloader": bootloader, "13-menu": menu, "14-interrupt": interrupt, "15-scheduler": scheduler, "16-mmu": mmu, "17-syscall": syscall, "18-i2c": i2c, "18-spi": spi, "19-usb": usb, "20-network": network}

def prove(which):
    bad = 0; print("in the emulator, QEMU raspi3ap:")
    for name in [p for w in which for p in programs(w)] or PROOFS:
        base = build(name)
        try:
            with Pi(name, base, card_for(name) if name in CARDS else None) as pi: ok, text = PROOFS[name](pi)
        except Missing as e: print(f"skip  {name:<15} not in this emulator: {e}", flush=True); continue
        bad += not ok; print(f"{'ok   ' if ok else 'WRONG'} {name:<15} {os.path.getsize(base + '.img'):>6} byte   {text}", flush=True)
    return bad

# ---- for the real board

FIRMWARE = ["bootcode.bin", "start.elf", "fixup.dat", "LICENCE.broadcom"]        # of Raspberry Pi Ltd., unchanged, only for use with a Raspberry Pi
FROM = "https://raw.githubusercontent.com/raspberrypi/firmware/0641c5bf25d185d5bf25d8dcafd1da6dc8fdbf68/boot/"
def real_card(name):
    to = os.path.join(work, "card-" + name); os.makedirs(to, exist_ok=True)
    for f in FIRMWARE:
        if not os.path.exists(os.path.join(work, f)): urllib.request.urlretrieve(FROM + f, os.path.join(work, f + ".new")); os.rename(os.path.join(work, f + ".new"), os.path.join(work, f))
        shutil.copy(os.path.join(work, f), to)
    shutil.copy(os.path.join(here, "config.txt"), to); shutil.copy(build(name) + ".img", os.path.join(to, "kernel8.img"))
    return f"{to}\nCopy these {len(os.listdir(to))} files onto an SD card with one FAT32 partition. Serial line: GPIO 14 and 15, 115200 baud, 3.3 V. Nobody has tried {name} on a real board yet: please tell us what you see."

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
    elif what == "dis" and rest: subprocess.run([tool("llvm-objdump"), "-d", build(programs(rest[0])[0]) + ".elf"], check=True)
    else: print(__doc__)
