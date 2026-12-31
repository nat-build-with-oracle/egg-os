// The program of this test: it switches the adapter on with the REAL programs/net-usb.h, unchanged, and sends test frames.
// The other end of the LAN cable (adapter.h) answers each frame that arrives whole. Who hears no answer sends again, as DHCP and TCP do
#define __asm__                                     // __asm__ volatile("dsb sy" ...) of an ARM: nothing to do here, and this PC may not know it
#define volatile(...)
#include "pi.h"
#include "net-usb.h"
#undef volatile
#undef __asm__
enum { DONE = 1, HALTED = 2, STALLED = 8, NAKED = 16, ACKED = 32, NOTYET = 64 };    // the names that model.cpp uses, and net-usb.h has not
enum { HIGH = 0, FULL = 1, LOW = 2, CONTROL = 0, INTERRUPT = 3 };
enum { DEVICES = 8 };

static u8 *const near = frame_in;                   // a bus address has only the low 30 bits: this tells the others
static bool ours(u8 *p, u32 n) {                    // all our buffers lie close together, and a transfer into frame_in has to end in it
    if (p >= frame_in && p < frame_in + sizeof frame_in) return p + n <= frame_in + sizeof frame_in;
    long far = p - frame_in; return far > -(1 << 24) && far < 1 << 24;
}

// A test frame: to whom, from whom, type 88B5 (free for experiments, IEEE 802), its number, how long the answer has to be, and a pattern
enum { HEAD = 17 };
static u8 letter(u32 number, u32 i, bool back) { return (u8)(i * 7 + (i >> 8) * 13 + number * 31) ^ (back ? 0xFF : 0); }
static void write_frame(u8 *f, const u8 *to, const u8 *from, u32 number, u32 answer, u32 n, bool back) {
    for (int i = 0; i < 6; i++) f[i] = to[i], f[6 + i] = from[i];
    f[12] = 0x88; f[13] = 0xB5; f[14] = number; f[15] = answer >> 8; f[16] = answer;
    for (u32 i = HEAD; i < n; i++) f[i] = letter(number, i, back);
}
static bool whole(const u8 *f, u32 n, const u8 *to, bool back) {
    if (n < 60 || n > 1514 || f[12] != 0x88 || f[13] != 0xB5) return false;
    for (int i = 0; i < 6; i++) if (f[i] != to[i]) return false;
    for (u32 i = HEAD; i < n; i++) if (f[i] != letter(f[14], i, back)) return false;
    return true;
}
static const u8 far_end[6] = { 0x02, 0, 0, 0, 0, 0x99 };

static u32 number, damaged, twice, longest;         // damaged, twice: answers that came broken, or again. longest: one call of net_send, in us
static bool send_frame(u32 n, u32 answer) {
    static u8 f[FRAME] BUFFER;
    write_frame(f, far_end, mac, number, answer, n, false);
    u32 begin = micros(); net_send(f, n); u32 took = micros() - begin;
    if (took > longest) longest = took;
    return true;
}
static bool hear(u32 which, u32 n, u32 ms) {
    for (u32 begin = micros(); micros() - begin < ms * 1000; ) {
        u32 got = net_receive();
        if (!got) continue;
        if (!whole(frame_in, got, mac, true)) { damaged++; continue; }
        if (frame_in[14] == (u8)which && got == n) return true;
        twice++;
    }
    return false;
}
// Prints ">", one + for each time that the frame had to be sent again, and "<" when the answer is there, whole
static bool talk(u32 n, u32 answer, u32 ms = 100) {
    number++; put('>');
    for (int tries = 0; tries < 6; tries++) {
        if (tries) put('+');
        send_frame(n, answer);
        if (hear(number, answer, ms)) { put('<'); return true; }
    }
    put('?'); return false;
}
static void (*what)();                              // what the case does when the adapter is ready
static void program() {
    const char *wrong = net_on();
    if (wrong) { say(wrong); net_off(); return; }
    for (int i = 0; i < 6; i++) { put("0123456789abcdef"[mac[i] >> 4]); put("0123456789abcdef"[mac[i] & 15]); }
    put(' ');
    if (what) what();
    net_off();
}
