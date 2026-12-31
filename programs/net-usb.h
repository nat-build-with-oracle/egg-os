// net-usb.h: a USB LAN adapter of the CDC Ethernet kind (ECM) at the port of the board. Whole frames go out and come in
// Seen working in the emulator only, with its full speed adapter. RTL8152 and RTL8153 of Realtek have ECM as their second
// configuration (their data sheets, 6.1.1), so they need no driver of their own; not tried on a board. An adapter behind a hub is not found
enum {                                              // DWC2, the host controller, as in 19
    AHB = USB + 0x008, CONFIG = USB + 0x00C, RESET = USB + 0x010, RXSIZE = USB + 0x024, TXSIZE = USB + 0x028,
    PERIODIC = USB + 0x100, HOST = USB + 0x400, NOW = USB + 0x408, PORT = USB + 0x440, CLOCKS = USB + 0xE00 };
#define CHANNEL(c)  REG(USB + 0x500 + 0x20 * (c))   // who to talk to; bit 31 starts
#define HAPPENED(c) REG(USB + 0x508 + 0x20 * (c))   // bit 0: all done, bit 1: the channel has halted
#define SIZE(c)     REG(USB + 0x510 + 0x20 * (c))
#define MEMORY(c)   REG(USB + 0x514 + 0x20 * (c))
enum { DATA0 = 0, DATA1 = 2, SETUP = 3 };
enum { BY_CONTROL = 0, BY_BULK = 2, BY_INTERRUPT = 3 };     // three kinds of endpoint
enum { OUT = 0, IN = 1 };                           // seen from the host
enum { FRAME = 2048 };                              // room for one frame: the longest is 1514; 2048 is a whole number of packets

static u32 address, packet = 8;                     // a new device answers at address 0, with packets of 8
static u32 packet_0, bulk_in, bulk_out, pid_in = DATA0, pid_out = DATA0;
static u8 mac[6], frame_in[FRAME] BUFFER;
static u32 vendor, product, speed, configuration;   // what is plugged in. speed: 0 high, 1 full, 2 low
static int cable = -1;                               // the LAN cable: 1 up, 0 down, -1 the adapter has not said

static void in_order(void) { __asm__ volatile("dsb sy" ::: "memory"); }     // what was written is in RAM, what is read comes from RAM

static void start(u32 c, u32 endpoint, u32 kind, u32 in, u32 pid, void *data, u32 n) {
    u32 packets = n ? (n + packet - 1) / packet : 1;
    u32 odd = kind == BY_INTERRUPT && !(REG(NOW) & 1);      // such a transfer says in which frame: the next one
    HAPPENED(c) = 0xFFFFFFFF;                       // forget what was before
    SIZE(c) = pid << 29 | packets << 19 | (in ? packets * packet : n);  // room for whole packets when we receive
    MEMORY(c) = (u32)(u64)data | 0xC0000000;        // the controller reads and writes RAM itself, with bus addresses
    in_order();
    CHANNEL(c) = 1u << 31 | odd << 29 | address << 22 | 1 << 20 | kind << 18 | in << 15 | endpoint << 11 | packet;
}
static u32 next_pid(u32 c) { return SIZE(c) >> 29 & 3; }    // the controller knows whether DATA0 or DATA1 is next
static u32 transfer(u32 endpoint, u32 kind, u32 in, u32 pid, void *data, u32 n) {   // through channel 0, and waits. 1: done
    for (u32 begin = micros(), errors = 0; ; rest(20)) {
        start(0, endpoint, kind, in, pid, data, n);
        while (!(HAPPENED(0) & 2))
            if (micros() - begin > 500000) {        // no answer: take the channel back, or we wait for ever
                CHANNEL(0) |= 1u << 30 | 1u << 31;
                while (!(HAPPENED(0) & 2) && micros() - begin < 600000) {}
                return 0;
            }
        in_order();
        if (HAPPENED(0) & 1) return 1;
        // IN: the controller asks again by itself while the device has nothing (NAK). OUT: it stops when the device has no
        // room (NAK, bit 4, or NYET, bit 6), and we go on from the packet that was not taken. 0x788: STALL and errors
        int lost = !in && kind == BY_BULK && HAPPENED(0) & 0x80 && !(HAPPENED(0) & 8) && ++errors < 3;      // USB 2.0, 10.2.6: up to three tries
        if (!lost && (in || kind == BY_INTERRUPT || HAPPENED(0) & 0x788 || !(HAPPENED(0) & 0x50) || micros() - begin > 500000)) return 0;
        u32 packets = n ? (n + packet - 1) / packet : 1, taken = packets - (SIZE(0) >> 19 & 0x3FF);
        if (taken >= packets) return 1;
        if (taken) pid = next_pid(0), data = (u8 *)data + taken * packet, n -= taken * packet;
    }
}
static int control(u32 type, u32 request, u32 value, u32 index, void *data, u32 n) {
    static u8 ask[8] BUFFER;
    ask[0] = type; ask[1] = request; ask[2] = value; ask[3] = value >> 8; ask[4] = index; ask[5] = index >> 8; ask[6] = n; ask[7] = n >> 8;
    u32 in = type >> 7;                             // bit 7: the device is the one who sends
    for (int tries = 0; tries < 3; tries++) {       // on a real wire a packet may be damaged
        if (transfer(0, BY_CONTROL, OUT, SETUP, ask, 8)
            && (!n || transfer(0, BY_CONTROL, in, DATA1, data, n))
            && transfer(0, BY_CONTROL, !(n && in), DATA1, 0, 0)) return 1;
        if (HAPPENED(0) & 8) return 0;              // STALL: the device does not want this, now or later
    }
    return 0;
}
static int power_on(void) {                         // the firmware switches the power of the controller on
    static volatile u32 m[8] BUFFER = { 32, 0, 0x28001, 8, 0, 3, 3, 0 };    // device 3 = USB; state 3 = on, and wait
    u32 begin = micros(), answer = 0, mine = (u32)(u64)m | 8;
    while (REG(MAILBOX + 0x38) & 0x80000000 && micros() - begin < 1000000) {}
    REG(MAILBOX + 0x20) = mine;
    while (answer != mine && micros() - begin < 1000000)                    // an answer to an older question is not ours
        if (!(REG(MAILBOX + 0x18) & 0x40000000)) answer = REG(MAILBOX);
    if (answer != mine) return 0;
    return (m[6] & 3) == 1;
}
static int settles(u32 bit, u32 want) {             // a bit of RESET, at most 100 ms: a controller without power never answers
    for (u32 begin = micros(); ((REG(RESET) & bit) != 0) != want; ) if (micros() - begin > 100000) return 0;
    return 1;
}
static const char *port_on(void) {                  // 0: a device waits at address 0
    if (!power_on()) return "no power for USB";
    if (!settles(1u << 31, 1)) return "the USB controller does not answer";        // until the bus inside the chip is idle
    REG(RESET) = 1; settles(1, 0);                  // the controller
    REG(CLOCKS) = 0; rest(100000);
    REG(CONFIG) |= 1 << 29; rest(50000);            // we are the host
    REG(AHB) = 1 << 5 | 1 << 4;                     // DMA, and "done" only when the last write to RAM is done
    REG(HOST) = 0;                                  // the PHY of the board is high speed: 30 or 60 MHz
    REG(RXSIZE) = 1024;                             // the FIFOs, in words, one after the other: receive,
    REG(TXSIZE) = 1024 << 16 | 1024;                // send (control and bulk), where it begins
    REG(PERIODIC) = 1024 << 16 | 2048;              // send (interrupt), where it begins
    REG(PORT) = 1 << 12;                            // 5 V on
    for (u32 begin = micros(); !(REG(PORT) & 1); )  // until something is plugged in
        if (micros() - begin > 3000000) return "nothing at the USB port";
    rest(100000);                                   // the plug has to sit still
    REG(PORT) = 1 << 12 | 1 << 8; rest(50000);      // port reset: here the two agree on high speed
    REG(PORT) = 1 << 12; rest(20000);
    speed = REG(PORT) >> 17 & 3;
    return REG(PORT) & 1 << 2 ? 0 : "the USB port did not switch on";
}
static int digit(u8 c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; }

// What find_ecm finds: two interfaces, one talks about the adapter and one carries the frames
static u32 talks, carries, setting, name_of_mac, notices, notices_packet;

// Looks through one configuration for ECM. Every length in it comes from the device, so each one is checked
static int find_ecm(const u8 *d, u32 total) {
    u32 ecm = 0, control = 0, data = 0, in = 0, out = 0, size = 0;
    name_of_mac = notices = 0;
    for (u32 i = 0; i + 2 <= total && d[i] >= 2 && i + d[i] <= total; i += d[i]) {
        const u8 *p = d + i;
        if (p[1] == 4 && p[0] >= 9) {               // an interface
            if (p[5] == 2 && p[6] == 6) ecm = 1;    // class 2, subclass 6: Ethernet Control Model
            control = p[5] == 2 && p[6] == 6;
            if (control) talks = p[2];
            data = p[5] == 10;                      // class 10: the one that carries the data
            if (data && p[4] == 2) carries = p[2], setting = p[3];              // the setting that has the two endpoints
        }
        if (p[1] == 0x24 && p[0] >= 13 && p[2] == 15) name_of_mac = p[3];       // the MAC address is a string of the device
        if (p[1] == 5 && p[0] >= 7 && data && (p[3] & 3) == BY_BULK) {          // a bulk endpoint
            size = p[4] | p[5] << 8;
            if (p[2] & 0x80) in = p[2] & 15; else out = p[2] & 15;
        }
        if (p[1] == 5 && p[0] >= 7 && control && (p[3] & 3) == BY_INTERRUPT && p[2] & 0x80)     // here it says whether the cable has a link
            notices = p[2] & 15, notices_packet = p[4] | p[5] << 8;
    }
    if (!ecm || !in || !out || size < 8 || size > 512 || size & (size - 1)) return 0;     // only 8, 16, 32, 64 and 512 are allowed; with 500 the controller would write past the buffer
    if (notices_packet < 8 || notices_packet > 64) notices = 0;     // a notice has 8 byte or more, and our buffer 64
    bulk_in = in; bulk_out = out; packet = size; return 1;
}
// A notice of n byte: A1 00, then 1 or 0 for the link. -1: it is about something else
static int link_in(const u8 *d, u32 n) { return n >= 8 && d[0] == 0xA1 && d[1] == 0 ? d[2] & 1 : -1; }
static void wait_for_link(void) {                   // the two ends of the cable agree on a speed first: that takes seconds
    static u8 d[64] BUFFER; u32 pid = DATA0;
    if (!notices) return;
    packet = notices_packet;
    for (u32 begin = micros(); cable != 1 && micros() - begin < 10000000; rest(10000)) {
        if (!transfer(notices, BY_INTERRUPT, IN, pid, d, packet)) continue;     // NAK: nothing new
        pid = next_pid(0);
        int said = link_in(d, packet - (SIZE(0) & 0x7FFFF));
        if (said >= 0) cable = said;
    }
}
static const char *net_on(void) {                   // 0: the adapter is ready, and mac says who it is
    static u8 d[512] BUFFER;
    const char *wrong = port_on();
    if (wrong) return wrong;
    if (!control(0x80, 6, 0x100, 0, d, 8)) return "the device does not answer";          // GET_DESCRIPTOR
    u32 first = d[7];
    if (first != 8 && first != 16 && first != 32 && first != 64) return "bad device descriptor";
    packet = first;
    if (!control(0x00, 5, 1, 0, 0, 0)) return "no address";                              // SET_ADDRESS
    address = 1; rest(10000);
    if (!control(0x80, 6, 0x100, 0, d, 18)) return "no device descriptor";
    vendor = d[8] | d[9] << 8; product = d[10] | d[11] << 8;
    if (d[4] == 9) return "this is a hub, the adapter has to be at the port of the board itself";
    u32 configurations = d[17] < 8 ? d[17] : 8, value = 0;
    for (u32 k = 0; k < configurations && !value; k++) {        // the emulated one offers RNDIS first, ECM second; Realtek its own way first
        if (!control(0x80, 6, 0x200 | k, 0, d, 9)) continue;
        u32 total = d[2] | d[3] << 8;
        if (total < 9 || total > sizeof d || !control(0x80, 6, 0x200 | k, 0, d, total)) continue;
        if (find_ecm(d, total)) value = d[5];
    }
    if (!value) return "no CDC Ethernet (ECM) configuration";
    configuration = value;
    u32 bulk_packet = packet; packet = packet_0 = first;       // control transfers keep the size of endpoint 0
    if (!control(0x00, 9, value, 0, 0, 0)) return "SET_CONFIGURATION refused";
    if (!control(0x01, 11, setting, carries, 0, 0)) return "SET_INTERFACE refused";
    if (!name_of_mac || !control(0x80, 6, 0x300 | name_of_mac, 0x409, d, 26) || d[0] < 26 || d[1] != 3) return "no MAC address";
    for (int i = 0; i < 6; i++) {                   // 12 hex digits, each in 2 byte (UTF-16)
        int high = digit(d[2 + 4 * i]), low = digit(d[4 + 4 * i]);
        if (high < 0 || low < 0) return "bad MAC address";
        mac[i] = high << 4 | low;
    }
    control(0x21, 0x43, 0x0C, talks, 0, 0);         // SET_ETHERNET_PACKET_FILTER: to us, and to all. A device may refuse
    wait_for_link();
    packet = bulk_packet;
    return cable == 0 ? "no link: is the LAN cable in at both ends?" : 0;    // one that never says anything may still work
}
static void wake(u32 endpoint) {                    // after STALL an endpoint stays halted until CLEAR_FEATURE, and begins again with DATA0
    u32 bulk_packet = packet; packet = packet_0;
    control(0x02, 1, 0, endpoint, 0, 0);
    packet = bulk_packet;
}
static int send_bulk(void *data, u32 n) {
    u32 done = transfer(bulk_out, BY_BULK, OUT, pid_out, data, n);
    if (!done && HAPPENED(0) & 8) { wake(bulk_out); pid_out = DATA0; return 0; }
    pid_out = next_pid(0);                          // also when it broke off: some packets may have arrived
    return done;
}
static void net_send(void *frame, u32 n) {
    if (!send_bulk(frame, n)) return;               // a lost frame: who waits for the answer asks again
    if (n % packet == 0) send_bulk(frame, 0);       // a short packet ends a frame, and one of 0 byte is short
}
// Never waits. Channel 1 is left open for the next frame. Gives the length of a frame in frame_in, or 0
static u32 net_receive(void) {
    static int open, torn;
    if (!open) { start(1, bulk_in, BY_BULK, IN, pid_in, frame_in, FRAME); open = 1; }
    if (!(HAPPENED(1) & 2)) return 0;
    in_order();
    open = 0;                                       // frame_in stays as it is until the next call
    if (HAPPENED(1) & 8) { wake(0x80 | bulk_in); pid_in = DATA0; return 0; }
    pid_in = next_pid(1);                           // also when it broke off
    u32 left = SIZE(1) & 0x7FFFF;                   // what was asked for and did not come
    if (!(HAPPENED(1) & 1)) { torn |= left < FRAME; return 0; }      // some packets had arrived: the next transfer brings only the rest
    if (torn) { torn = 0; return 0; }
    return left > FRAME ? 0 : FRAME - left;
}
static void net_off(void) {                         // before another kernel starts: nothing may write into RAM any more
    REG(RESET) = 1; while (REG(RESET) & 1) {}
}
