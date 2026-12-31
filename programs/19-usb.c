// 19: a USB keyboard at the port of the board itself, with no driver but these lines
#include "pi.h"
enum {                                              // DWC2, the host controller
    AHB = USB + 0x008, CONFIG = USB + 0x00C, RESET = USB + 0x010, HOST = USB + 0x400, PORT = USB + 0x440,
    CHANNEL = USB + 0x500, HAPPENED = USB + 0x508, SIZE = USB + 0x510, MEMORY = USB + 0x514 };
enum { DATA0 = 0, DATA1 = 2, SETUP = 3 };
static u32 address, packet = 8;                     // a new device answers at address 0
static u32 slow;                                    // bit 17 of a channel: the device speaks 1.5 Mbit/s

static void power_on(void) {                        // ask the firmware for the power of the USB controller
    static volatile u32 ask[8] BUFFER = { sizeof ask, 0, 0x28001, 8, 8, 3, 3, 0 };   // device 3 = USB; 3 = on, and wait
    u32 begin = micros();                           // a second at most for the firmware
    while (REG(MAILBOX + 0x38) & 0x80000000 && micros() - begin < 1000000) {}
    REG(MAILBOX + 0x20) = (u32)(u64)ask | 8;
    while (REG(MAILBOX + 0x18) & 0x40000000 && micros() - begin < 1000000) {}
    (void)REG(MAILBOX);
}

static u32 transfer(u32 endpoint, u32 in, u32 pid, void *data, u32 n) {     // through channel 0. 1: done
    u32 packets = n ? (n + packet - 1) / packet : 1;
    REG(HAPPENED) = 0xFFFFFFFF;                     // forget what was before
    REG(SIZE) = pid << 29 | packets << 19 | (in ? packets * packet : n);
    REG(MEMORY) = (u32)(u64)data | 0xC0000000;      // the controller reads and writes RAM itself, with bus addresses
    REG(CHANNEL) = 1u << 31 | address << 22 | 1 << 20 | (endpoint ? 3 : 0) << 18 | in << 15 | endpoint << 11 | slow | packet;
    for (u32 begin = micros(); !(REG(HAPPENED) & 2); )                      // until the channel has halted
        if (micros() - begin > 1000000) return 0;   // unplugged: it never does
    return REG(HAPPENED) & 1;
}
static int control(u32 type, u32 request, u32 value, void *data, u32 n) {
    static u8 ask[8] BUFFER;
    ask[0] = type; ask[1] = request; ask[2] = value; ask[3] = value >> 8; ask[6] = n; ask[7] = n >> 8;
    return transfer(0, 0, SETUP, ask, 8)                                    // the request
        && (!n || transfer(0, 1, DATA1, data, n))                           // what the device says to it
        && transfer(0, !n, DATA1, 0, 0);                                    // received
}
static void port_on(void) {
    power_on();
    REG(RESET) = 1; while (REG(RESET) & 1) {}       // the controller
    REG(CONFIG) |= 1 << 29; rest(50000);            // we are the host
    REG(AHB) = 1 << 5;                              // DMA
    REG(USB + 0x024) = 1024;                        // the FIFOs, in words, one after the other: receive,
    REG(USB + 0x028) = 1024 << 16 | 1024;           // send (control and bulk), where it begins
    REG(USB + 0x100) = 1024 << 16 | 2048;           // send (interrupt), where it begins
    REG(HOST) = 0;                                  // the clock of this chip's PHY: 30 or 60 MHz
    REG(PORT) = 1 << 12;                            // 5 V on
    while (!(REG(PORT) & 1)) {}                     // until something is plugged in
    rest(100000);                                   // the plug has to sit still
    REG(PORT) = 1 << 12 | 1 << 8; rest(50000);      // port reset: the device answers at address 0 now
    REG(PORT) = 1 << 12; rest(20000);
    slow = (REG(PORT) >> 17 & 3) == 2 ? 1 << 17 : 0;    // the speed of what answered
}
static char letter(u8 code) { return code >= 4 && code < 30 ? 'a' + code - 4 : code == 0x2C ? ' ' : code == 0x28 ? '\n' : 0; }

void main(void) {
    static u8 d[256] BUFFER; u32 pid = DATA0, keyboard = 0;
    uart_on(); port_on();
    control(0x80, 6, 0x100, d, 8);                  // GET_DESCRIPTOR: how long may a packet be?
    if (d[7] == 16 || d[7] == 32 || d[7] == 64) packet = d[7];              // nothing else but 8 is allowed: never trust a length from outside
    control(0x00, 5, 1, 0, 0); address = 1; rest(10000);                    // SET_ADDRESS
    control(0x80, 6, 0x100, d, 18);
    say("device "); hex(d[9] << 8 | d[8], 4); say(":"); hex(d[11] << 8 | d[10], 4);
    control(0x80, 6, 0x200, d, 9);                  // the configuration: first how long it is, then all of it
    u32 all = d[2] | d[3] << 8;
    if (all > 248) all = 248;                       // d has 256 byte, and up to 7 more are read behind i
    control(0x80, 6, 0x200, d, all);
    for (u32 i = 0; i < all && d[i]; i += d[i])     // a length of 0 would go round for ever
        if (d[i + 1] == 4) { say(" class "); hex(d[i + 5], 1); keyboard = d[i + 5] == 3 && d[i + 7] == 1; }        // 3 = HID, 1 = keyboard
    control(0x00, 9, d[5], 0, 0);                   // SET_CONFIGURATION
    control(0x21, 11, 0, 0, 0);                     // SET_PROTOCOL: reports of 8 byte
    say(keyboard ? " keyboard\n" : " no keyboard\n");
    packet = 8;
    for (;;) {
        static u8 now[8] BUFFER, before[8];
        rest(10000);
        if (!transfer(1, 1, pid, now, 8)) continue; // NAK: nothing new
        pid = DATA0 + DATA1 - pid;
        for (int i = 2; i < 8; i++) {
            int held = 0;
            for (int k = 2; k < 8; k++) held |= now[i] == before[k];
            if (now[i] && !held && letter(now[i])) put(letter(now[i]));     // a key that was not down before
        }
        for (int i = 0; i < 8; i++) before[i] = now[i];
    }
}
