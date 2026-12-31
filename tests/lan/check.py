"""The real programs/net-usb.h, unchanged, against a model of the USB of the board and of LAN adapters (adapter.h). On this PC, no board.
    python3 tests/run.py lan                 one line for each case
    python3 tests/run.py lan broken [FILE]   break a copy in many places: does the model notice each one?
    python3 tests/run.py lan mended [FILE]   the mends that we propose, in a copy
    python3 tests/run.py lan with FILE       another net-usb.h
The controller is the one of ../usb/model.cpp. It needs a C++ compiler: clang++, or the one that CXX names. COUNTS=1 shows what the adapter counted"""
import importlib.util, os, pathlib, subprocess, sys, tempfile

here = pathlib.Path(__file__).resolve().parent
programs = here.parent.parent / "programs"
spec = importlib.util.spec_from_file_location("usb_check", here.parent / "usb" / "check.py")
usb = importlib.util.module_from_spec(spec)
spec.loader.exec_module(usb)

# (what is broken, the line as it is, the line as it is not allowed to be). All in net-usb.h
BROKEN = [
    ("only the first configuration is looked at", "k < configurations && !value", "k < 1 && !value"),
    ("the setting with the two endpoints is not chosen", 'if (!control(0x01, 11, setting, carries, 0, 0)) return "SET_INTERFACE refused";', ""),
    ("no packet of 0 byte after a multiple of 512", "if (n % packet == 0) send_bulk(frame, 0);", ""),
    ("the toggle for sending stays as it is", "pid_out = next_pid(0);", ""),
    ("the toggle for receiving stays as it is", "pid_in = next_pid(1);", ""),
    ("the toggle of the notices stays as it is", "pid = next_pid(0);\n        int said", "int said"),
    ("nobody waits for the link", "    wait_for_link();\n", ""),
    ("a wait for the link of 2 s", "< 10000000; rest(10000)", "< 2000000; rest(10000)"),
    ("any notice counts as one about the link", "&& d[0] == 0xA1 && d[1] == 0 ?", "?"),
    ("room for one packet only when we receive", "(in ? packets * packet : n)", "(in ? packet : n)"),
    ("one packet for every transfer", "u32 packets = n ? (n + packet - 1) / packet : 1;\n    u32 odd", "u32 packets = 1;\n    u32 odd"),
    ("bulk packets go to endpoint 0's size", "    packet = bulk_packet;\n", ""),
    ("control transfers are tried once", "tries < 3; tries++", "tries < 1; tries++"),
    ("an adapter that is busy counts as broken after 100 ms", "micros() - begin > 500000) {", "micros() - begin > 100000) {"),
    ("no end to the wait for an answer", "if (micros() - begin > 500000) {        // no answer", "if (0) {        // no answer"),
    ("the address in RAM is not a bus address", "(u32)(u64)data | 0xC0000000", "(u32)(u64)data & 0x3FFFFFFF"),
    ("the data stage begins with DATA0", "transfer(0, BY_CONTROL, in, DATA1, data, n)", "transfer(0, BY_CONTROL, in, DATA0, data, n)"),
    ("the packet filter goes to the wrong interface", "control(0x21, 0x43, 0x0C, talks, 0, 0)", "control(0x21, 0x43, 0x0C, carries, 0, 0)"),
    ("the power of the controller is not asked for", 'if (!power_on()) return "no power for USB";', ""),
    ("bulk packets are sent again from the start after no room", "if (taken) pid = next_pid(0), data = (u8 *)data + taken * packet, n -= taken * packet;", ""),
]

# What we propose for net-usb.h
MENDS = [
    ("a packet of a frame that got lost: send it again, as with no room", "for (u32 begin = micros(); ; rest(20)) {", "for (u32 begin = micros(), errors = 0; ; rest(20)) {"),
    (None, "        if (in || kind == BY_INTERRUPT ||",
     """        int lost = !in && kind == BY_BULK && HAPPENED(0) & 0x80 && !(HAPPENED(0) & 8) && ++errors < 3;      // USB 2.0, 10.2.6: up to three tries
        if (!lost && (in || kind == BY_INTERRUPT ||"""),
    (None, "|| micros() - begin > 500000) return 0;", "|| micros() - begin > 500000)) return 0;"),
    ("a bulk endpoint that has halted: wake it", "static u32 bulk_in, bulk_out,", "static u32 packet_0, bulk_in, bulk_out,"),
    (None, "u32 bulk_packet = packet; packet = first;", "u32 bulk_packet = packet; packet = packet_0 = first;"),
    (None, "static int send_bulk(void *data, u32 n) {",
     """static void wake(u32 endpoint) {                    // after STALL an endpoint stays halted until CLEAR_FEATURE, and begins again with DATA0
    u32 bulk_packet = packet; packet = packet_0;
    control(0x02, 1, 0, endpoint, 0, 0);
    packet = bulk_packet;
}
static int send_bulk(void *data, u32 n) {"""),
    (None, "    pid_out = next_pid(0);                          // also", "    if (!done && HAPPENED(0) & 8) { wake(bulk_out); pid_out = DATA0; return 0; }\n    pid_out = next_pid(0);                          // also"),
    (None, "    pid_in = next_pid(1);                           // also", "    if (HAPPENED(1) & 8) { wake(0x80 | bulk_in); pid_in = DATA0; return 0; }\n    pid_in = next_pid(1);                           // also"),
    ("the rest of a frame that broke off is not a frame", "    static int open;\n", "    static int open, torn;\n"),
    (None, "    if (!(HAPPENED(1) & 1)) return 0;\n    u32 left = SIZE(1) & 0x7FFFF;                   // what was asked for and did not come\n",
     """    u32 left = SIZE(1) & 0x7FFFF;                   // what was asked for and did not come
    if (!(HAPPENED(1) & 1)) { torn |= left < FRAME; return 0; }      // some packets had arrived: the next transfer brings only the rest
    if (torn) { torn = 0; return 0; }
"""),
]


def build(folder, text):
    """The model with this net-usb.h. It lies in a folder without pi.h, so the compiler finds that of ../usb"""
    (folder / "net-usb.h").write_text(text)
    out = folder / "model"
    done = subprocess.run([os.environ.get("CXX", "clang++"), "-std=c++17", "-O1", "-w", "-Wno-c++11-narrowing", "-Wno-narrowing", "-fno-exceptions", "-fno-rtti", "-DLAN",
                           "-I", folder, "-I", here.parent / "usb", here.parent / "usb" / "model.cpp", "-o", out], capture_output=True, text=True)
    if done.returncode:
        sys.exit("the model does not compile:\n" + done.stderr[:3000])
    return out


usb.build = build                                   # usb.run() and the rest are the same


def main(argv):
    file = pathlib.Path(argv[1]) if len(argv) == 2 else programs / "net-usb.h"
    if len(argv) > 2 or argv and argv[0] not in ("with", "mended", "broken"):
        sys.exit(__doc__)
    text = file.read_text()
    with tempfile.TemporaryDirectory() as t:
        folder = pathlib.Path(t)
        if argv and argv[0] == "broken":
            return usb.noticed(text, folder, BROKEN, "net-usb.h")
        if argv and argv[0] == "mended":
            for name, old, new in MENDS:
                text = usb.change(text, old, new)
                if name:
                    print("mend: ", name)
        return usb.run(text, folder)
