"""The real programs/usb.h and 19-keyboard.c, unchanged, against a model of the USB of the board (model.cpp). On this PC, no board.
    python3 tests/run.py usb                 one line for each case
    python3 tests/run.py usb broken [FILE]   break a copy in many places: does the model notice each one?
    python3 tests/run.py usb mended [FILE]   the mends that we propose, in a copy
    python3 tests/run.py usb with FILE       another usb.h
It needs a C++ compiler: clang++, or the one that CXX names. COUNTS=1 shows the split transactions of each case."""
import os, pathlib, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor

here = pathlib.Path(__file__).resolve().parent
programs = here.parent.parent / "programs"

# (what is broken, the line as it is, the line as it is not allowed to be). All in usb.h
BROKEN = [
    ("the complete split goes out one microframe too early", "until_microframe(2 + i", "until_microframe(1 + i"),
    ("the start split goes out in microframe 6", "until_microframe(0", "until_microframe(5"),
    ("the start split goes out in any microframe", "if (type == INTERRUPT) until_microframe(0);", ""),
    ("only one complete split, NYET is the end", " ? 3 : 500)", " ? 1 : 1)"),
    ("the bit for a complete split is missing", "split | 1 << 16", "split"),
    ("the hub address stands in the wrong bits", "d->tt_hub << 7", "d->tt_hub << 8"),
    ("the port of the hub is missing", "d->tt_hub << 7 | d->tt_port", "d->tt_hub << 7"),
    ("the low speed bit is missing", "(d->speed == LOW) << 17", "0 << 17"),
    ("no split at all", "if (parent && speed != HIGH)", "if (0)"),
    ("a hub behind a hub: the wrong translator", "h->speed == HIGH ? parent : h->tt_hub", "parent"),
    ("the data toggle stays as it is", "d->toggle = DATA0 + DATA1 - d->toggle;", ""),
    ("the data toggle does not begin again after a halt", "0x80 | d->ep, 0, 0); d->toggle = DATA0;", "0x80 | d->ep, 0, 0);"),
    ("the data stage begins with DATA0", "u32 done = 0, pid = DATA1;", "u32 done = 0, pid = DATA0;"),
    ("packets of 8 for every device", "if (ok) d->packet = b[7];", ""),
    ("the address in RAM is not a bus address", "(u32)(u64)dma | 0xC0000000", "(u32)(u64)dma & 0x3FFFFFFF"),
    ("the port register is written back as it was read", "~(1 << 1 | 1 << 2 | 1 << 3 | 1 << 5 | clear)", "~clear"),
    ("no time after SET_ADDRESS", "== 0;         // SET_ADDRESS\n    rest(10000);", "== 0;\n"),
    ("the reset of the port is too short", "port_write(1 << 8, 0); rest(50000);", "port_write(1 << 8, 0); rest(5000);"),
    ("NAK counts as a broken packet", "    return happened & NAKED ? NAK : FAILED;\n}", "    return FAILED;\n}"),
    ("XACTPOS does not say that it is the whole packet", "1u << 31 | 3 << 14 |", "1u << 31 | 2 << 14 |"),
    ("only two of the three complete splits", "(type == INTERRUPT ? 3 : 500)", "(type == INTERRUPT ? 2 : 500)"),
    ("only two of the three complete splits, later version", "(periodic ? 3 : 500)", "(periodic ? 2 : 500)"),
    ("every transfer asks for an odd microframe", "odd << 29", "1 << 29"),
    ("SETUP calls itself DATA0", "0, SETUP, 8) < 0", "0, DATA0, 8) < 0"),
    ("nobody asks the keyboard for reports of 8 byte", "request(d, 0x21, 11, 0, interface, 0, 0);", ""),
    ("STALL is not looked at", "if (happened & STALLED) return STALL;", ""),
    ("one try for a complete split of an interrupt endpoint", "split && type == INTERRUPT ? 3 : 1", "1"),
    ("a lost control answer begins with a new start split", "happened & GARBLED && ++errors < 3", "0"),
    ("CLEAR_TT_BUFFER only for OUT", "u32 in = 0; in < 2; in++", "u32 in = 0; in < 1; in++"),
    ("the first part of a report is the whole", "if (have == n || !got || have > sizeof first) return have;", "return have;"),
    ("the first part counts when the second is broken", "if (have && happened & NOTYET) return have;", "if (have) return have;"),
    ("devices behind a hub stay when the hub is gone", "if (c->used && c->parent == address_of(d)) forget(c);", ""),
]

# What we propose for usb.h, for the version of this branch and for the later one that has most of it already. Each one makes a red case green.
# A short report may be the first part of a longer one: ask once more. We do not trust HCTSIZ to say that it was MDATA; the driver for the Pi does not either
JOIN = """        if (type == INTERRUPT && in && happened & DONE) {   // a report over the edge of a microframe comes in two parts (USB 2.0, 11.20.4)
            int got = outcome(happened, in, n);
            if (have + got > n) return FAILED;
            for (int k = got; k--; ) dma[have + k] = dma[k];
            for (u32 k = 0; k < have; k++) dma[k] = first[k];
            have += got;
            if (have == n || !got || have > sizeof first) return have;
            for (u32 k = 0; k < have; k++) first[k] = dma[k];
            continue;                               // it is short: is there more? If not, the hub says NYET
        }
        if (have && happened & NOTYET) return have;
"""
MENDS = [
    ("three tries for a complete split of an interrupt endpoint", "address << 22 | 1 << 20 |", "address << 22 | (split && type == INTERRUPT ? 3 : 1) << 20 |"),
    ("a control answer that was not heard: ask the hub again; a report in two parts: put it together",
     """    for (u32 i = 0; i < (type == INTERRUPT ? 3 : 500); i++) {""",
     """    static u8 first[64]; u32 have = 0, errors = 0;
    for (u32 i = 0; i < (type == INTERRUPT ? 3 : 500); i++) {"""),
    (None,
     """        if (happened & DONE || !(happened & (NOTYET | ACKED))) return outcome(happened, in, n);
""",
     """        if (type == CONTROL && happened & 1 << 7 && ++errors < 3) continue;  // the answer was lost. The hub still has it: do not start again
""" + JOIN + """        if (happened & DONE || !(happened & (NOTYET | ACKED))) return outcome(happened, in, n);
"""),
    (None, "    return type == INTERRUPT ? NAK : FAILED;        // the hub never", "    if (have) return have;\n    return type == INTERRUPT ? NAK : FAILED;        // the hub never"),
    ("a control transfer that failed: empty the buffer of the hub, for both directions",
     "static int packet(const struct device *d,",
     """static int control(const struct device *d, u32 address, u32 type, u32 request, u32 value, u32 index, void *data, u32 n);
static int give_up(const struct device *d, u32 address) {   // the hub may still hold the old transaction, and would ignore the next one
    if (d->tt_hub) for (u32 in = 0; in < 2; in++)
        control(&devices[d->tt_hub - 1], d->tt_hub, 0x23, 8, in << 15 | address << 4, 1, 0, 0);      // CLEAR_TT_BUFFER
    return FAILED;
}
static int packet(const struct device *d,"""),
    (None, "if (got == FAILED && ++errors == 3) return FAILED;", "if (got == FAILED && ++errors == 3) return give_up(d, address);"),
    (None, "if (micros() - begin > 500000) return FAILED;", "if (micros() - begin > 500000) return give_up(d, address);"),
]
LATER = [
    ("a report in two parts: put it together", "    for (u32 i = 0; i < (periodic ? 3 : 500); i++) {", "    static u8 first[64]; u32 have = 0;\n    for (u32 i = 0; i < (periodic ? 3 : 500); i++) {"),
    (None, "        if (happened & DONE) return outcome(happened, in, n);\n", JOIN + "        if (happened & DONE) return outcome(happened, in, n);\n"),
    (None, "    return periodic ? NAK : FAILED;", "    if (have) return have;\n    return periodic ? NAK : FAILED;"),
]


def build(folder, usb):
    """The model with this usb.h. The programs lie in a folder without pi.h and screen.h, so the compiler finds ours"""
    (folder / "usb.h").write_text(usb)
    (folder / "19-keyboard.c").write_text((programs / "19-keyboard.c").read_text())
    out = folder / "model"
    done = subprocess.run([os.environ.get("CXX", "clang++"), "-std=c++17", "-O1", "-w", "-Wno-c++11-narrowing", "-Wno-narrowing", "-fno-exceptions", "-fno-rtti",
                           "-I", folder, "-I", here, here / "model.cpp", "-o", out], capture_output=True, text=True)
    if done.returncode:
        sys.exit("the model does not compile:\n" + done.stderr[:3000])
    return out


def cases(model):
    """(ok, text) of each case"""
    def one(i):
        try:
            done = subprocess.run([model, str(i)], capture_output=True, text=True, timeout=60)
            return done.returncode == 0, done.stdout.rstrip() or f"WRONG case {i}: it ended with {done.returncode}"
        except subprocess.TimeoutExpired:
            return False, f"WRONG case {i}: it does not end"
    with ThreadPoolExecutor(4) as pool:
        yield from pool.map(one, range(int(subprocess.run([model], capture_output=True, text=True).stdout)))


def change(text, old, new):
    if text.count(old) != 1:
        sys.exit(f"The file has changed: this stands {text.count(old)} times in it, not once. Correct check.py\n{old}")
    return text.replace(old, new)


def run(usb, folder):
    wrong = total = 0
    for ok, text in cases(build(folder, usb)):
        print(text, flush=True)
        total += 1
        wrong += not ok
    print(f"{total - wrong} of {total} ok, in the model on a PC. A model is not a board")
    return 1 if wrong else 0


def noticed(text, folder, broken, name_of_file):
    """Breaks a copy in one place after the other. It counts only when a case that is ok today becomes wrong"""
    before = [ok for ok, _ in cases(build(folder, text))]
    missed = tried = 0
    for name, old, new in broken:
        if text.count(old) != 1:
            print(f"-     {name}: this {name_of_file} has other lines there, not tried")
            continue
        tried += 1
        now = [ok for ok, _ in cases(build(folder, change(text, old, new)))]
        bad = sum(was and not ok for was, ok in zip(before, now))
        missed += not bad
        print(f"{'ok   ' if bad else 'WRONG'} {name}: {bad} of {sum(before)} cases say WRONG", flush=True)
    print(f"{tried - missed} of {tried} broken copies noticed, in the model on a PC")
    return 1 if missed or tried < 5 else 0


def main(argv):
    usb = (programs / "usb.h").read_text()
    with tempfile.TemporaryDirectory() as t:
        folder = pathlib.Path(t)
        if not argv:
            return run(usb, folder)
        if argv[0] == "with" and len(argv) == 2:
            return run(pathlib.Path(argv[1]).read_text(), folder)
        if argv[0] == "mended":
            if len(argv) == 2:
                usb = pathlib.Path(argv[1]).read_text()
            for name, old, new in LATER if LATER[0][1] in usb else MENDS:
                usb = change(usb, old, new)
                if name:
                    print("mend: ", name)
            return run(usb, folder)
        if argv[0] == "broken":
            if len(argv) == 2:
                usb = pathlib.Path(argv[1]).read_text()
            return noticed(usb, folder, BROKEN, "usb.h")
        sys.exit(__doc__)
