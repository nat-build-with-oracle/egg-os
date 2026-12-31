// net-usb.h: a USB LAN adapter of the CDC Ethernet kind (ECM) at the port of the board. Whole frames go out and come in
enum {                                              // DWC2, the host controller, as in 19
    AHB = USB + 0x008, CONFIG = USB + 0x00C, RESET = USB + 0x010, HOST = USB + 0x400, PORT = USB + 0x440 };
#define CHANNEL(c)  REG(USB + 0x500 + 0x20 * (c))   // who to talk to; bit 31 starts
#define HAPPENED(c) REG(USB + 0x508 + 0x20 * (c))   // bit 0: all done, bit 1: the channel has halted
#define SIZE(c)     REG(USB + 0x510 + 0x20 * (c))
#define MEMORY(c)   REG(USB + 0x514 + 0x20 * (c))
enum { DATA0 = 0, DATA1 = 2, SETUP = 3 };
enum { BY_CONTROL = 0, BY_BULK = 2 };               // two kinds of endpoint
enum { OUT = 0, IN = 1 };                           // seen from the host
enum { FRAME = 2048 };                              // room for one frame: the longest is 1514; 2048 is a whole number of packets

static u32 address, packet = 8;                     // a new device answers at address 0, with packets of 8
static u32 bulk_in, bulk_out, pid_in = DATA0, pid_out = DATA0;
static u8 mac[6], frame_in[FRAME] BUFFER;

static void start(u32 c, u32 endpoint, u32 kind, u32 in, u32 pid, void *data, u32 n) {
    u32 packets = n ? (n + packet - 1) / packet : 1;
    HAPPENED(c) = 0xFFFFFFFF;                       // forget what was before
    SIZE(c) = pid << 29 | packets << 19 | (in ? packets * packet : n);  // room for whole packets when we receive
    MEMORY(c) = (u32)(u64)data | 0xC0000000;        // the controller reads and writes RAM itself, with bus addresses
    CHANNEL(c) = 1u << 31 | address << 22 | 1 << 20 | kind << 18 | in << 15 | endpoint << 11 | packet;
}
static u32 transfer(u32 endpoint, u32 kind, u32 in, u32 pid, void *data, u32 n) {   // through channel 0, and waits. 1: done
    start(0, endpoint, kind, in, pid, data, n);
    for (u32 begin = micros(); !(HAPPENED(0) & 2); )
        if (micros() - begin > 500000) {            // no answer: take the channel back, or we wait for ever
            CHANNEL(0) |= 1u << 30 | 1u << 31;
            while (!(HAPPENED(0) & 2) && micros() - begin < 600000) {}
            return 0;
        }
    return HAPPENED(0) & 1;
}
static int control(u32 type, u32 request, u32 value, u32 index, void *data, u32 n) {
    static u8 ask[8] BUFFER;
    ask[0] = type; ask[1] = request; ask[2] = value; ask[3] = value >> 8; ask[4] = index; ask[5] = index >> 8; ask[6] = n; ask[7] = n >> 8;
    u32 in = type >> 7;                             // bit 7: the device is the one who sends
    return transfer(0, BY_CONTROL, OUT, SETUP, ask, 8)
        && (!n || transfer(0, BY_CONTROL, in, DATA1, data, n))
        && transfer(0, BY_CONTROL, !(n && in), DATA1, 0, 0);
}
static int port_on(void) {
    REG(RESET) = 1; while (REG(RESET) & 1) {}       // the controller
    REG(CONFIG) |= 1 << 29; rest(50000);            // we are the host
    REG(AHB) = 1 << 5;                              // DMA
    REG(HOST) = 1;                                  // 48 MHz
    REG(PORT) = 1 << 12;                            // 5 V on
    for (u32 begin = micros(); !(REG(PORT) & 1); )  // until something is plugged in
        if (micros() - begin > 3000000) return 0;
    REG(PORT) = 1 << 12 | 1 << 8; rest(50000);      // port reset
    REG(PORT) = 1 << 12; rest(20000);
    return 1;
}
static int digit(u8 c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; }

// Looks through one configuration for ECM. Every length in it comes from the device, so each one is checked
static int find_ecm(const u8 *d, u32 total, u32 *interface, u32 *setting, u32 *name_of_mac) {
    u32 ecm = 0, data = 0, in = 0, out = 0, size = 0;
    for (u32 i = 0; i + 2 <= total && d[i] >= 2 && i + d[i] <= total; i += d[i]) {
        const u8 *p = d + i;
        if (p[1] == 4 && p[0] >= 9) {               // an interface
            if (p[5] == 2 && p[6] == 6) ecm = 1;    // class 2, subclass 6: Ethernet Control Model
            data = p[5] == 10;                      // class 10: the one that carries the data
            if (data && p[4] == 2) *interface = p[2], *setting = p[3];          // the setting that has the two endpoints
        }
        if (p[1] == 0x24 && p[0] >= 13 && p[2] == 15) *name_of_mac = p[3];      // the MAC address is a string of the device
        if (p[1] == 5 && p[0] >= 7 && data && (p[3] & 3) == BY_BULK) {          // a bulk endpoint
            size = p[4] | p[5] << 8;
            if (p[2] & 0x80) in = p[2] & 15; else out = p[2] & 15;
        }
    }
    if (!ecm || !in || !out || size < 8 || size > 512 || size & (size - 1)) return 0;     // only 8, 16, 32, 64 and 512 are allowed; with 500 the controller would write past the buffer
    bulk_in = in; bulk_out = out; packet = size; return 1;
}
static const char *net_on(void) {                   // 0: the adapter is ready, and mac says who it is
    static u8 d[512] BUFFER;
    if (!port_on()) return "nothing at the USB port";
    if (!control(0x80, 6, 0x100, 0, d, 8)) return "the device does not answer";          // GET_DESCRIPTOR
    u32 first = d[7];
    if (first != 8 && first != 16 && first != 32 && first != 64) return "bad device descriptor";
    packet = first;
    if (!control(0x00, 5, 1, 0, 0, 0)) return "no address";                              // SET_ADDRESS
    address = 1; rest(10000);
    if (!control(0x80, 6, 0x100, 0, d, 18)) return "no device descriptor";
    u32 configurations = d[17] < 8 ? d[17] : 8, value = 0, interface = 0, setting = 0, name = 0;
    for (u32 k = 0; k < configurations && !value; k++) {        // the emulated one offers RNDIS first, ECM second
        if (!control(0x80, 6, 0x200 | k, 0, d, 9)) continue;
        u32 total = d[2] | d[3] << 8;
        if (total < 9 || total > sizeof d || !control(0x80, 6, 0x200 | k, 0, d, total)) continue;
        if (find_ecm(d, total, &interface, &setting, &name)) value = d[5];
    }
    if (!value) return "no CDC Ethernet (ECM) configuration";
    u32 bulk_packet = packet; packet = first;       // control transfers keep the size of endpoint 0
    if (!control(0x00, 9, value, 0, 0, 0)) return "SET_CONFIGURATION refused";
    if (!control(0x01, 11, setting, interface, 0, 0)) return "SET_INTERFACE refused";
    if (!name || !control(0x80, 6, 0x300 | name, 0x409, d, 26) || d[0] < 26 || d[1] != 3) return "no MAC address";
    for (int i = 0; i < 6; i++) {                   // 12 hex digits, each in 2 byte (UTF-16)
        int high = digit(d[2 + 4 * i]), low = digit(d[4 + 4 * i]);
        if (high < 0 || low < 0) return "bad MAC address";
        mac[i] = high << 4 | low;
    }
    control(0x21, 0x43, 0x0C, 0, 0, 0);             // SET_ETHERNET_PACKET_FILTER: to us, and to all. A device may refuse
    packet = bulk_packet;
    return 0;
}
static void net_send(void *frame, u32 n) {
    if (!transfer(bulk_out, BY_BULK, OUT, pid_out, frame, n)) return;    // a lost frame: who waits for the answer asks again
    pid_out = SIZE(0) >> 29 & 3;                    // the controller knows whether DATA0 or DATA1 is next
    if (n % packet == 0 && transfer(bulk_out, BY_BULK, OUT, pid_out, frame, 0))         // a short packet ends a frame
        pid_out = SIZE(0) >> 29 & 3;
}
// Never waits. Channel 1 is left open for the next frame. Gives the length of a frame in frame_in, or 0
static u32 net_receive(void) {
    static int open;
    if (!open) { start(1, bulk_in, BY_BULK, IN, pid_in, frame_in, FRAME); open = 1; }
    if (!(HAPPENED(1) & 2)) return 0;
    open = 0;                                       // frame_in stays as it is until the next call
    if (!(HAPPENED(1) & 1)) return 0;
    pid_in = SIZE(1) >> 29 & 3;
    u32 left = SIZE(1) & 0x7FFFF;                   // what was asked for and did not come
    return left > FRAME ? 0 : FRAME - left;
}
static void net_off(void) {                         // before another kernel starts: nothing may write into RAM any more
    REG(RESET) = 1; while (REG(RESET) & 1) {}
}
