// usb.h: a USB host for keyboards: the controller (DWC2), hubs, and finding what is plugged in. 19-usb.c is the simple one
// Seen working in QEMU only. QEMU does not look at the low speed bit or at HCSPLT, and its hub is full speed.
// The lines for split transactions have run against a model of the controller and the hub (pi.py, split) that we wrote
// after the USB 2.0 specification, chapter 11: it shows the order and the microframes, not the real chip. Not tried on a board.
// Facts about the registers and their timing as the drivers of Linux (dwc2) and Circle use them; no code from either.

enum {                                              // registers of the DWC2 host controller
    AHB = USB + 0x008, CONFIG = USB + 0x00C, RESET = USB + 0x010, RXSIZE = USB + 0x024, TXSIZE = USB + 0x028,
    PERIODIC = USB + 0x100, HOST = USB + 0x400, FRAME = USB + 0x408, PORT = USB + 0x440, CLOCKS = USB + 0xE00,
    CHANNEL = USB + 0x500, SPLIT = USB + 0x504, HAPPENED = USB + 0x508, SIZE = USB + 0x510, MEMORY = USB + 0x514 };
enum { DONE = 1, HALTED = 2, STALLED = 8, NAKED = 16, ACKED = 32, NOTYET = 64, GARBLED = 128 };    // bits of HAPPENED. GARBLED: no answer, or a damaged one
enum { HIGH = 0, FULL = 1, LOW = 2 };               // the speed, as the port register numbers it
enum { CONTROL = 0, INTERRUPT = 3 };                // kinds of endpoint
enum { DATA0 = 0, DATA1 = 2, SETUP = 3 };           // what a data packet calls itself
enum { NAK = -1, STALL = -2, FAILED = -3 };         // a transfer that gave no data
enum { OTHER, HUB, KEYBOARD };
enum { DEVICES = 8 };

struct device {
    u8 used, fresh, kind, speed, parent, port;      // parent: the number of the hub, 0 = the port of the board. fresh: just plugged in
    u8 tt_hub, tt_port;                             // the high speed hub that speaks slowly for us, 0 = none
    u16 size; u8 packet, ep, toggle, ports;             // packet: of endpoint 0. ep, size: the interrupt endpoint
    u32 every, next;                                // microseconds between two questions, and when the next one is due
};
static struct device devices[DEVICES];              // the address of devices[i] is i + 1
static volatile u8 dma[1024] BUFFER;                       // the one place where the controller reads and writes

static void tell(char c) { put(c); print_char(c); } // to the serial line and to the screen
static void tells(const char *s) { while (*s) tell(*s++); }
static void tell_hex(u32 v) { for (int i = 12; i >= 0; i -= 4) tell("0123456789abcdef"[v >> i & 15]); }
static u32 address_of(const struct device *d) { return d - devices + 1; }

// ---- one transaction on channel 0

static u32 channel(const struct device *d, u32 address, u32 ep, u32 type, u32 size, u32 in, u32 pid, u32 n, u32 split, u32 odd) {
    REG(HAPPENED) = 0xFFFFFFFF;                     // forget what was before
    REG(SPLIT) = split;
    REG(SIZE) = pid << 29 | 1 << 19 | n;            // always one packet: the same way with and without a split
    REG(MEMORY) = (u32)(u64)dma | 0xC0000000;
    u32 often = split && type == INTERRUPT ? 3 : 1;          // a split that got no answer is sent again at once, by the controller itself (11.18.4, rule 6)
    u32 limit = type == INTERRUPT ? 20000 : 500000;
    REG(CHANNEL) = 1u << 31 | odd << 29 | address << 22 | often << 20 | type << 18 | (d->speed == LOW) << 17 | in << 15 | ep << 11 | size;
    u32 begin = micros();
    while (!(REG(HAPPENED) & HALTED))
        if (micros() - begin > limit) {             // nothing answers, perhaps it was unplugged
            REG(CHANNEL) |= 1u << 31 | 1 << 30;     // ask the channel to stop
            begin = micros();
            while (!(REG(HAPPENED) & HALTED) && micros() - begin < 1000) {}
            return 0;
        }
    return REG(HAPPENED);
}
static int outcome(u32 happened, u32 in, u32 n) {
    if (happened & STALLED) return STALL;
    if (happened & DONE) return in ? n - (REG(SIZE) & 0x7FFFF) : n;          // SIZE counts down what did not come
    return happened & NAKED ? NAK : FAILED;
}
// A periodic transfer says whether it wants an odd or an even (micro)frame, and goes out in the first one that fits.
// This waits for microframe m (a frame of 1 ms has 8 of 125 us), or up to "late" after it, and gives back what to say for the one after m
static u32 until_microframe(u32 m, u32 late) {
    u32 begin = micros();
    while (((REG(FRAME) - m) & 7) > late && micros() - begin < 2000) {}
    return !(m & 1);
}
// One data packet. Behind a high speed hub a slow device takes two steps: "start split" gives the hub the order,
// the hub carries it out at the slow speed, and "complete split" fetches the result
static int once(const struct device *d, u32 address, u32 ep, u32 type, u32 size, u32 in, u32 pid, u32 n) {
    u32 periodic = type == INTERRUPT, errors = 0;
    if (!d->tt_hub) return outcome(channel(d, address, ep, type, size, in, pid, n, 0, periodic && !(REG(FRAME) & 1)), in, n);
    u32 split = 1u << 31 | 3 << 14 | d->tt_hub << 7 | d->tt_port;           // 3: the whole packet at once
    // The start goes out in microframe 1, the hub speaks to the device in 2, and the result can be fetched in 3, 4 and 5 (11.18.4)
    u32 happened = channel(d, address, ep, type, size, in, pid, n, split, periodic && until_microframe(0, 0));
    if (!(happened & ACKED)) return happened & NAKED ? NAK : FAILED;        // the hub did not take the order
    static u8 first[64]; u32 have = 0;
    for (u32 i = 0; i < (periodic ? 3 : 500); i++) {
        u32 odd = periodic && until_microframe(2 + i, 1);
        if (!periodic) rest(125);
        happened = channel(d, address, ep, type, size, in, pid, in ? n : 0, split | 1 << 16, odd);      // what goes out went with the start
        if (type == INTERRUPT && in && happened & DONE) {   // a report over the edge of a microframe comes in two parts (USB 2.0, 11.20.4)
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
        if (happened & DONE) return outcome(happened, in, n);
        // The answer of the hub was lost. It keeps the result: ask for it again. A new start would do the whole thing twice (11.17.1)
        if (!periodic && happened & GARBLED && ++errors < 3) continue;
        if (!(happened & (NOTYET | ACKED))) return outcome(happened, in, n);
    }
    if (have) return have;
    return periodic ? NAK : FAILED;                 // the hub never had the result
}
static int control(const struct device *d, u32 address, u32 type, u32 request, u32 value, u32 index, void *data, u32 n);
// CLEAR_TT_BUFFER, 11.17.5: after a failed split the hub may still keep the packet, and it has room for two only.
// Endpoint 0 of this address, in both directions. The 1: we leave a hub in the setting where it has one translator for all ports
static int give_up(const struct device *d, u32 address) {
    if (d->tt_hub) for (u32 in = 0; in < 2; in++)
        control(&devices[d->tt_hub - 1], d->tt_hub, 0x23, 8, in << 15 | CONTROL << 11 | address << 4, 1, 0, 0);
    return FAILED;
}
static int packet(const struct device *d, u32 address, u32 size, u32 in, u32 pid, u32 n) {      // a control packet, until it is taken
    u32 begin = micros(), errors = 0; int got;
    while ((got = once(d, address, 0, CONTROL, size, in, pid, n)) == NAK || got == FAILED) {
        if (got == FAILED && ++errors == 3) return give_up(d, address);
        if (micros() - begin > 500000) return give_up(d, address);
        rest(100);
    }
    return got;
}
// A request on endpoint 0: 8 byte of question, then what the device sends (n byte, or none), then the receipt
static int control(const struct device *d, u32 address, u32 type, u32 request, u32 value, u32 index, void *data, u32 n) {
    u8 ask[8] = { type, request, value, value >> 8, index, index >> 8, n, n >> 8 };
    for (int i = 0; i < 8; i++) dma[i] = ask[i];
    if (packet(d, address, d->packet, 0, SETUP, 8) < 0) return FAILED;
    u32 done = 0, pid = DATA1;
    while (done < n) {
        int got = packet(d, address, d->packet, 1, pid, d->packet);
        if (got < 0) return got;
        for (int i = 0; i < got && done < n; i++) ((u8 *)data)[done++] = dma[i];
        pid = DATA0 + DATA1 - pid;
        if (got < d->packet) break;                 // a short packet is the last one
    }
    return packet(d, address, d->packet, !n, DATA1, n ? 0 : d->packet) < 0 ? FAILED : (int)done;
}
static int request(const struct device *d, u32 type, u32 what, u32 value, u32 index, void *data, u32 n) {
    return control(d, address_of(d), type, what, value, index, data, n);
}
static int poll(struct device *d, u8 *into, u32 n) {        // ask the interrupt endpoint once. NAK: nothing new
    int got = once(d, address_of(d), d->ep, INTERRUPT, d->size, 1, d->toggle, d->size);
    if (got == STALL) { request(d, 0x02, 1, 0, 0x80 | d->ep, 0, 0); d->toggle = DATA0; }      // CLEAR_FEATURE: endpoint halt
    if (got < 0) return got;
    d->toggle = DATA0 + DATA1 - d->toggle;
    for (u32 i = 0; i < n; i++) into[i] = i < (u32)got ? dma[i] : 0;
    return got;
}

// ---- what is plugged in

static void path(u32 parent, u32 port) {            // 1.2 = port 2 of the hub at port 1, as QEMU writes it
    if (parent) { path(devices[parent - 1].parent, devices[parent - 1].port); tell('.'); }
    if (port > 9) tell('1');
    tell('0' + port % 10);
}
static void forget(struct device *d) {              // it was unplugged, and with a hub everything behind it
    for (struct device *c = devices; c < devices + DEVICES; c++) if (c->used && c->parent == address_of(d)) forget(c);
    tells("port "); path(d->parent, d->port); tells(" gone\n");
    d->used = 0;
}
static struct device *found_at(u32 parent, u32 port) {
    for (struct device *d = devices; d < devices + DEVICES; d++) if (d->used && d->parent == parent && d->port == port) return d;
    return 0;
}
static int attach(u32 parent, u32 port, u32 speed);

static void hub_port(struct device *hub, u32 port) {        // look at one port of a hub and do what has changed
    u8 s[4];
    if (request(hub, 0xA3, 0, 0, port, s, 4) != 4) return;  // GET_STATUS: s[0], s[1] how it is, s[2] what changed
    for (u32 bit = 0; bit < 5; bit++) if (s[2] >> bit & 1) request(hub, 0x23, 1, 16 + bit, port, 0, 0);     // CLEAR_FEATURE: seen
    struct device *d = found_at(address_of(hub), port);
    if (d && (s[2] & 1 || (s[0] & 3) != 3)) { forget(d); d = 0; }    // bit 1 is 0: the hub switched the port off after an error. Begin again
    if (d || !(s[0] & 1)) return;
    rest(100000);                                   // the plug may still move
    for (int tries = 0; tries < 3; tries++) {       // some devices do not answer the first time
        request(hub, 0x23, 3, 4, port, 0, 0);       // SET_FEATURE: reset this port
        for (int i = 0; i < 50; i++) { rest(10000); if (request(hub, 0xA3, 0, 0, port, s, 4) == 4 && s[2] & 1 << 4) break; }
        request(hub, 0x23, 1, 20, port, 0, 0);      // reset seen
        rest(10000);
        if (request(hub, 0xA3, 0, 0, port, s, 4) != 4 || !(s[0] & 2)) return;        // bit 1: the port is enabled
        if (attach(address_of(hub), port, s[1] & 2 ? LOW : s[1] & 4 ? HIGH : FULL)) return;
        request(hub, 0x23, 1, 1, port, 0, 0);       // switch the port off: it must not answer at an address that we use again
    }
}
static void hub_on(struct device *hub) {
    u8 h[8];
    if (request(hub, 0xA0, 6, 0x2900, 0, h, 7) < 7) return;  // the hub descriptor
    hub->ports = h[2] > 15 ? 15 : h[2];
    for (u32 p = 1; p <= hub->ports; p++) request(hub, 0x23, 3, 8, p, 0, 0);    // power for the port
    rest(h[5] * 2000 > 100000 ? h[5] * 2000 : 100000);       // h[5]: until the power is good, in 2 ms
    for (u32 p = 1; p <= hub->ports; p++) hub_port(hub, p);
}
static void hub_changes(struct device *hub) {       // the hub has one bit for each port that changed
    u8 bits[2];
    if (poll(hub, bits, 2) < 0) return;
    u32 changed = bits[0] | bits[1] << 8;
    for (u32 p = 1; p <= hub->ports && hub->used; p++) if (changed >> p & 1) hub_port(hub, p);
}

static int attach(u32 parent, u32 port, u32 speed) {        // a new device answers at address 0. 1: it is ours now
    static u8 b[256];
    struct device *d = devices;
    while (d < devices + DEVICES && d->used) d++;
    if (d == devices + DEVICES) { tells("too many devices\n"); return 0; }
    d->kind = OTHER; d->speed = speed; d->parent = parent; d->port = port; d->packet = 8; d->ep = 0; d->toggle = DATA0; d->ports = 0;
    d->tt_hub = d->tt_port = 0;
    if (parent && speed != HIGH) {                  // who translates: the nearest high speed hub on the way
        const struct device *h = &devices[parent - 1];
        d->tt_hub = h->speed == HIGH ? parent : h->tt_hub; d->tt_port = h->speed == HIGH ? port : h->tt_port;
    }
    int ok = control(d, 0, 0x80, 6, 0x100, 0, b, 8) == 8;   // GET_DESCRIPTOR: how long may a packet be?
    if (ok) d->packet = b[7];
    if (d->packet != 8 && d->packet != 16 && d->packet != 32 && d->packet != 64) ok = 0;     // nothing else is allowed. With 0 control() would never end
    ok = ok && control(d, 0, 0x00, 5, address_of(d), 0, 0, 0) == 0;         // SET_ADDRESS
    rest(10000);
    ok = ok && request(d, 0x80, 6, 0x100, 0, b, 18) == 18;
    u32 vendor = b[8] | b[9] << 8, product = b[10] | b[11] << 8;
    ok = ok && request(d, 0x80, 6, 0x200, 0, b, 9) == 9;    // the configuration: first how long it is, then all of it
    u32 total = b[2] | b[3] << 8;
    if (total > sizeof b) total = sizeof b;
    ok = ok && request(d, 0x80, 6, 0x200, 0, b, total) == (int)total;
    if (!ok) { tells("port "); path(parent, port); tells(" does not answer\n"); return 0; }
    u32 kind = OTHER, interface = 0, interval = 0;
    for (u32 i = 0; i + 1 < total && b[i] >= 2 && i + b[i] <= total; i += b[i]) {     // a descriptor may not be longer than what came
        if (b[i + 1] == 4 && b[i] >= 9) {                        // an interface. A keyboard may have several: take its boot keyboard
            if (d->ep) break;
            kind = b[i + 5] == 9 ? HUB : b[i + 5] == 3 && b[i + 6] == 1 && b[i + 7] == 1 ? KEYBOARD : OTHER;
            interface = b[i + 2];
        }
        if (b[i + 1] == 5 && b[i] >= 7 && kind != OTHER && !d->ep && b[i + 2] & 0x80 && (b[i + 3] & 3) == 3) {      // an interrupt endpoint, in
            d->ep = b[i + 2] & 15; d->size = (b[i + 4] | b[i + 5] << 8) & 0x7FF; interval = b[i + 6]; d->kind = kind;
            if (kind == KEYBOARD) break;
        }
    }
    if (d->ep && (!d->size || d->size > sizeof dma)) d->ep = 0, d->kind = OTHER;     // more than our buffer holds: not used
    if (request(d, 0x00, 9, b[5], 0, 0, 0) < 0) { tells("port "); path(parent, port); tells(" does not answer\n"); return 0; }     // SET_CONFIGURATION
    if (d->kind == KEYBOARD) {
        request(d, 0x21, 11, 0, interface, 0, 0);   // SET_PROTOCOL: reports of 8 byte
        request(d, 0x21, 10, 0, interface, 0, 0);   // SET_IDLE: only report changes. A keyboard may refuse
    }
    if (!interval) interval = 1;                    // high speed: 2 to the power (n - 1) microframes; else milliseconds
    d->every = speed == HIGH ? 125u << (interval > 16 ? 15 : interval - 1) : interval * 1000;
    d->next = micros();
    d->used = d->fresh = 1;
    tells("port "); path(parent, port); tell(' '); tell_hex(vendor); tell(':'); tell_hex(product);
    tells(speed == HIGH ? " high speed" : speed == LOW ? " low speed" : " full speed");
    if (d->tt_hub) tells(" split");
    tells(d->kind == HUB ? " hub\n" : d->kind == KEYBOARD ? " keyboard\n" : " not used\n");
    if (d->kind == HUB) hub_on(d);
    return 1;
}

// ---- the controller and the port of the board

static void usb_power(void) {                       // the firmware switches the power of the controller on (tag 0x28001)
    static volatile u32 m[8] BUFFER = { 32, 0, 0x28001, 8, 0, 3, 3, 0 };    // device 3 = USB; state 3 = on, and wait
    u32 begin = micros(), answer = 0, mine = (u32)(u64)m | 8;
    while (REG(MAILBOX + 0x38) & 0x80000000 && micros() - begin < 1000000) {}
    REG(MAILBOX + 0x20) = mine;
    while (answer != mine && micros() - begin < 1000000)                    // an answer to an older question is not ours
        if (!(REG(MAILBOX + 0x18) & 0x40000000)) answer = REG(MAILBOX);
    if (answer != mine || (m[6] & 3) != 1) tells("no power for USB\n");
}
static void settles(u32 bit, u32 want) {            // a bit of RESET, at most 100 ms: a controller without power never answers
    u32 begin = micros();
    while (((REG(RESET) & bit) != 0) != want) if (micros() - begin > 100000) { tells("the USB controller does not answer\n"); return; }
}
static void port_write(u32 set, u32 clear) {        // bits 1, 2, 3 and 5 are cleared by writing 1: do not write them back
    REG(PORT) = (REG(PORT) & ~(1 << 1 | 1 << 2 | 1 << 3 | 1 << 5 | clear)) | set;
}
static void usb_on(void) {
    usb_power();
    settles(1u << 31, 1);                           // until the bus inside the chip is idle
    REG(CONFIG) &= ~(1 << 4 | 1 << 3);              // its PHY inside this chip: UTMI, 8 bits wide. A boot loader may have left something else
    REG(RESET) = 1; settles(1, 0);                  // the controller
    REG(CLOCKS) = 0; rest(100000);
    REG(CONFIG) |= 1 << 29; rest(50000);            // we are the host
    REG(AHB) = 1 << 5 | 1 << 4;                     // DMA, and wait until a write to RAM is done
    REG(HOST) &= ~3;                                // the PHY of the board is high speed: 30 or 60 MHz
    REG(RXSIZE) = 1024;                             // room in the controller, in words: received, to send, periodic
    REG(TXSIZE) = 1024 << 16 | 1024;
    REG(PERIODIC) = 1024 << 16 | 2048;
    REG(RESET) = 0x10 << 6 | 1 << 5; settles(1 << 5, 0);                    // empty all send queues
    REG(RESET) = 1 << 4; settles(1 << 4, 0);                                // and the receive queue
    port_write(1 << 12, 0);                         // 5 V on
}
static void root_port(void) {                       // the port of the board: plugged in, unplugged?
    static u32 last;
    u32 s = REG(PORT);
    struct device *d = found_at(0, 1);
    if (s & 1 << 1 || (d && !(s & 1))) { port_write(1 << 1, 0); if (d) forget(d); d = 0; last = micros() - 1000000; }
    if (d || !(s & 1) || micros() - last < 1000000) return;  // one that does not answer is tried again after a second
    last = micros();
    rest(100000);
    port_write(1 << 8, 0); rest(50000);             // port reset: the device answers at address 0 now
    port_write(0, 1 << 8); rest(20000);
    port_write(1 << 1, 0);                          // what the reset did to the line is not a new plug
    attach(0, 1, REG(PORT) >> 17 & 3);
}
