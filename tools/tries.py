#!/usr/bin/env python3
"""tries.py [3 7 ...]   does what each lesson asks the reader to try, in a copy of programs/, and looks whether the lesson says the truth about it"""
import importlib.util, os, re, shutil, sys, tempfile, time
sys.dont_write_bytecode = True; root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
def typed(*pairs):          # types a line at the shell, waits for its answer, then the next one: a kernel that is busy with the card does not read the UART. Gives back the screen
    def go(pi):
        pi.shows(">")
        for line, answer in pairs: pi.types(line + "\r"); seen = pi.shows(answer)
        return " / ".join(l for l in seen if l)
    return go
# chapter: program, [(file, what stands there, what the reader writes, how many places)], what must come back (a pattern), how to look (None: the proof of the program)
TRIES = {
 1: ("01-kernel", [("01-kernel.S", "    b   .\n", "    add  x0, x0, #1\n    b    _start\n", 1)], r"pc = 0x8000[04]", None),
 2: ("02-gpio", [("02-gpio.S", "    str  w2, [x0, #0x1C] ", "    str  w2, [x0, #0x28] ", 1)], r"= 001, GPLEV0 bit 29 was \[0\]", None),
 3: ("03-uart", [("uart.inc", "    orr  w1, w1, #(4 << 12)         // pin 14 = 100 = ALT0: TX\n    orr  w1, w1, #(4 << 15)         // pin 15 = 100 = ALT0: RX\n", "", 1)], r"serial line: 'Hello\\n'", None),
 4: ("04-framebuffer", [("screen.h", "0x48006, 4, 0, 0, ", "0x48006, 4, 0, 1, ", 1)], r"rgb\(192, 96, 32\)", None),
 5: ("05-console", [("screen.h", "glyph[y] >> x & 1", "glyph[y] >> (7 - x) & 1", 1)], r"the first says '\?\?\?\? ", None),
 6: ("06-keyboard", [("06-keyboard.S", "    ldr  w2, [x0]                   // DR: the key\n", "    ldr  w2, [x0]\n    add  w2, w2, #1\n", 1)], r"^dbu$", lambda pi: (time.sleep(.5), pi.types("cat"), pi.hears("dbu", 5))[2]),
 7: ("07-shell", [("07-shell.c", '    { "echo", echo },\n', '    { "echo", echo },\n    { "about", about },\n', 1), ("07-shell.c", "static const struct command table[]", 'static void about(char *_) { print("my own kernel\\n"); }\n\nstatic const struct command table[]', 1)], r"> about / my own kernel", typed(("about", "my own"))),
 8: ("08-sdcard", [("08-sdcard.c", "sd_read(9, b)", "sd_read(10, b)", 1)], r"block 9 wrong 1fe", None),
 9: ("09-fat32", [("pi.py", "[:6000]", "[:9000]", 1)], r"size 002328 / (\w{4} > ){3}end", None),
 10: ("10-files", [("fat.h", "    sd_write(at, shelf);                            // 2:", "    // sd_write(at, shelf);                         // 2:", 1)], r"written.*no such file", typed(("write note.txt hello", "written"), ("cat note.txt", "no such"))),
 11: ("11-level", [("start.S", "    b.hs ready\n", "    b    ready\n", 1)], r"bss deadbeef", None),
 12: ("12-bootloader", [("12-bootloader.S", "#0x1000000", "#0x2000000", 2)], r"says 'Hello\\n'", None),
 13: ("13-menu", [("boot.h", "0xEDB88320", "0xEDB88321", 1)], r"a: wrong sum", lambda pi: pi.hears("sum", 8)),
 14: ("14-interrupt", [("14-interrupt.c", "timer_again(10); ticks++;", "ticks++;", 1)], r"^''$", lambda pi: (pi.hears("EL1\n"), repr(pi.says(3))[:80])[1]),
 15: ("15-scheduler", [("15-scheduler.c", "timer_again(100)", "timer_again(10)", 1)], r"^(1\d|2\d) changes in 2 s", None),
 16: ("16-mmu", [("16-mmu.c", "    REG(0x404000) = 1; ", "    map(0x404000, page_alloc());\n    REG(0x404000) = 1; ", 1)], r"no abort", lambda pi: pi.hears("abort", 5)),
 17: ("17-syscall", [("17-syscall.c", '" mov x8, #1\\n" ', '" mov x8, #2\\n" ', 1)], r"^class 15 at", lambda pi: pi.hears("\n", 5)),
 18: ("18-i2c", [("18-i2c.c", "REG(ADDRESS) = 0x48", "REG(ADDRESS) = 0x49", 1)], r"^error", lambda pi: pi.hears("\n", 5)),
 19: ("19-usb", [("19-usb.c", "'a' + code - 4", "'A' + code - 4", 1)], r"came: 'HELLO USB'", None),
 20: ("20-network", [("net-ip.h", "put16(ip + 10, checksum(0, ip, 20));", "put16(ip + 10, checksum(0, ip, 20) + 1);", 1)], r"no address by DHCP", lambda pi: pi.hears("started\n", 20)),
}
bad = 0
for n in [int(a) for a in sys.argv[1:]] or TRIES:
    name, edits, want, look = TRIES[n]; lesson = open(os.path.join(root, "course", "lessons", f"{n:02d}.md"), encoding="utf-8").read()
    for file, a, b, _ in edits:                             # the lesson shows these very lines
        for l in b.split("\n"): assert l.strip() in lesson, (n, file, l)
    copy = tempfile.mkdtemp(prefix="egg-try-"); there = os.path.join(copy, "programs"); shutil.copytree(os.path.join(root, "programs"), there, ignore=shutil.ignore_patterns(".work", "__pycache__"))
    for file, a, b, times in edits:
        p = os.path.join(there, file); s = open(p, encoding="utf-8").read(); assert s.count(a) == times, (n, file, a, s.count(a)); open(p, "w", encoding="utf-8").write(s.replace(a, b))
    spec = importlib.util.spec_from_file_location(f"pi{n}", os.path.join(there, "pi.py")); m = importlib.util.module_from_spec(spec); spec.loader.exec_module(m)
    try:
        base = m.build(name)
        with m.Pi(name, base, m.card_for(name) if name in m.CARDS else None) as pi: got = look(pi) if look else m.PROOFS[name](pi)[1]
        ok = bool(re.search(want, got, re.S)); bad += not ok; print("ok   " if ok else "WRONG", n, got.strip()[:260], flush=True)
    except m.Missing as e: print("skip ", n, e, flush=True)
    finally: shutil.rmtree(copy, ignore_errors=True)
sys.exit(bool(bad))
