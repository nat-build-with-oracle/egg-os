// model.c: the SD card controller of the Raspberry Pi 3 (EMMC, address 0x3F300000) and an SD card, on a PC, in virtual time.
// It is stricter than QEMU: it takes time for everything, it loses what the real controller may lose, and it says which rule was broken.
// Facts come from (nothing is copied):
//   [BCM]   BCM2835 ARM Peripherals, chapter 5 (EMMC): the registers and their bits; chapter 6: the functions of the pins
//   [HC]    SD Host Controller Simplified Specification 3.00: inhibit bits 2.2.9, interrupts 2.2.17, clock 3.2, errors 3.10
//   [SD]    SD Physical Layer Simplified Specification: states 4.1, start 4.2.3, responses 4.9, card status 4.10, timing 4.12
//   [LINUX] drivers/mmc/host/sdhci-iproc.c: a second write to the SAME register within two clocks of the card may be lost, DATA excepted; it waits
//           four clocks after each write up to 400 kHz, 10 us while there is no clock; the data timeout counts the card clock. core/block.c: status after a write
//   [UBOOT] drivers/mmc/bcm2835_sdhci.c says it of writes to any registers. The model takes this stricter reading: a loss seen here may never be seen on a chip
// What nobody of these says about this chip is an option, and run.py tries both sides
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <setjmp.h>
#include "model.h"
typedef uint32_t u32; typedef uint64_t u64;

struct model m = { .base = 250000000, .kind = 2, .stick = 1, .reset_us = 100, .init_ms = 200, .busy_us = 2000, .access_us = 1000, .patience = 30, .limit = 600 };
u32 regs[REGS];                                     // the memory behind REG(): a read finds here what the model has put in, a write leaves here what it says
static u64 now;                                     // nanoseconds since the power came
jmp_buf stopped;

enum { BLOCKS = 0x04, ARG = 0x08, CMD = 0x0C, RESP = 0x10, DATA = 0x20, STATUS = 0x24, CONTROL0 = 0x28, CONTROL1 = 0x2C, INTR = 0x30, SHOWN = 0x34 };
enum { DONE = 1, DATA_DONE = 2, WRITE_RDY = 1 << 4, READ_RDY = 1 << 5, ERR = 1 << 15,
       CTO = 1 << 16, CCRC = 1 << 17, CEND = 1 << 18, CBAD = 1 << 19, DTO = 1 << 20, DCRC = 1 << 21 };         // [BCM] INTERRUPT

static struct {
    u32 blocks, arg, cmd, resp[4], c0, c1, intr, shown;
    int cmd_on, dat_on;                             // the two inhibit bits
    u64 last_write; u32 last_reg; int wrote;        // for the spacing
    u64 clock_since; int changed_on;
    u32 buffer[128]; int words, filling, reading, bad;   // the 512 bytes between DATA and the wire
    int answered;                                   // a response has come since the last command
} hc;

// ---- things that will happen

static struct event { u64 when; void (*what)(u32); u32 with; } soon[16];
static void later(u64 ns, void (*what)(u32), u32 with) {
    for (int i = 0; i < 16; i++) if (!soon[i].what) { soon[i] = (struct event){ now + ns, what, with }; return; }
    fprintf(stderr, "model: too many events\n"); exit(9);
}
static void never(void (*what)(u32)) { for (int i = 0; i < 16; i++) if (soon[i].what == what) soon[i].what = 0; }
static void happen(void) {                          // in the order of time
    for (;;) {
        int k = -1;
        for (int i = 0; i < 16; i++) if (soon[i].what && soon[i].when <= now && (k < 0 || soon[i].when < soon[k].when)) k = i;
        if (k < 0) return;
        struct event e = soon[k]; soon[k].what = 0; e.what(e.with);
    }
}

// ---- a rule is broken: say it once for each place, go on as the hardware might

static char told[64][160]; static int tolds;
static const char *reg_name(u32 r) {
    switch (r) { case BLOCKS: return "BLOCKS"; case ARG: return "ARGUMENT"; case CMD: return "COMMAND"; case RESP: return "RESPONSE"; case DATA: return "DATA"; case STATUS: return "STATUS";
        case CONTROL1: return "CONTROL1"; case INTR: return "INTERRUPT"; case SHOWN: return "SHOWN"; } return "another register";
}
#define RULE(...) do { char t[160]; snprintf(t, sizeof t, __VA_ARGS__); rule(t); } while (0)
static void rule(const char *t) {
    for (int i = 0; i < tolds; i++) if (!strcmp(told[i], t)) return;
    if (tolds < 64) strcpy(told[tolds++], t);
    printf("rule %s\n", t);
}

// ---- the card. [SD] figure 4-1 and 4-2

enum { IDLE, READY, IDENT, STBY, TRAN, SENDING, RCV, PRG };
static struct { int state, app, asked8; u32 rca, errors; u64 ready_at; } card = { TRAN, 0, 0, 0x4711, 0 };    // the firmware has used it before us
static int seen[64];                               // how often each command came
static FILE *journal;

static int fault(const char *kind, int index) {     // is this fault wanted at this command? "silent@17#3x2": the third and fourth CMD17
    for (int i = 0; i < m.faults; i++) {
        struct fault *f = &m.fault[i];
        if (!strcmp(f->kind, kind) && f->index == index && seen[index] >= f->from && seen[index] < f->from + f->times) return 1;
    }
    return 0;
}
static u32 reg_of(int pin) { return regs[(GPIO_AT + pin / 10 * 4) / 4] >> pin % 10 * 3 & 7; }
static int wired(void) {                            // [BCM] 6.2: the slot is on pins 48 to 53, the WiFi chip on 34 to 39; ALT3 (111) joins either to this controller
    int slot = 1, wifi = 0;
    for (int p = 48; p < 54; p++) if (reg_of(p) != 7) slot = 0;
    for (int p = 34; p < 40; p++) if (reg_of(p) == 7) wifi = 1;
    if (wifi) rule("the WiFi chip is on the same controller as the card (pins 34 to 39)");
    return slot && !wifi;
}
static u32 status_word(int before) { u32 s = before << 9 | (before != PRG) << 8 | card.app << 5 | card.errors; card.errors = 0; return s; }

enum { NO = -1, R0, R1, R1B, R2, R3, R6, R7 };
static int refuse(void) { card.errors |= 1 << 22; card.app = 0; return NO; }                                   // [SD] 4.10.1: ILLEGAL_COMMAND stands in the next response
static int card_takes(int index, u32 arg, u32 *r) { // what the card says to a command
    int s = card.state, app = card.app;
    seen[index]++;
    if (!m.kind || !wired()) return index ? NO : R0;
    if (fault("gone", index)) m.kind = 0;
    if (!m.kind || fault("silent", index)) return index ? NO : R0;
    if (index == 0) {
        if (now < hc.clock_since + 74 * m.clock_ns) rule("CMD0 before the card had 74 clocks");                // [SD] 6.4.1
        card.state = IDLE; card.app = card.asked8 = 0; card.rca = 0; card.errors = 0; card.ready_at = 0; return R0;
    }
    if (app && index == 41) {
        card.app = 0;
        if (s != IDLE) return refuse();
        if (!(arg & 0xFF8000)) { r[0] = 0xFF8000; return R3; }                  // only asks for the voltages
        if (!card.ready_at) card.ready_at = now + (u64)m.init_ms * 1000000;     // [SD] 4.2.3: up to one second from the first ACMD41
        int may = m.kind != 2 || (card.asked8 && arg >> 30 & 1);                // a card of high capacity says ready only to a host that knows such cards
        int ready = may && m.init_ms >= 0 && now >= card.ready_at;
        r[0] = 0xFF8000 | (ready ? 1u << 31 | (m.kind == 2) << 30 : 0);
        if (ready) card.state = READY;
        return R3;
    }
    card.app = 0;
    switch (index) {
    case 8:
        if (s != IDLE || m.kind == 3) return refuse();                          // a card of version 1 does not know CMD8
        if ((arg >> 8 & 15) != 1) return NO;
        card.asked8 = 1; r[0] = arg & 0xFFF; return R7;
    case 55: if (arg >> 16 != card.rca) return NO; card.app = 1; r[0] = status_word(s); return R1;
    case 2: if (s != READY) return refuse(); card.state = IDENT; r[0] = 0x12345678; return R2;
    case 3: if (s != IDENT && s != STBY) return refuse(); card.rca = card.rca == 0xB368 ? 0xB369 : 0xB368; card.state = STBY; r[0] = card.rca << 16 | s << 9 | 1 << 8; return R6;
    case 7:
        if (arg >> 16 != card.rca) { if (s == TRAN) card.state = STBY; return NO; }
        if (s != STBY) return refuse();
        card.state = TRAN; r[0] = status_word(s); return R1B;
    case 12:
        if (s != SENDING && s != RCV) return refuse();
        card.state = TRAN; r[0] = status_word(s); return R1B;
    case 13: if (arg >> 16 != card.rca || s < STBY) return NO; r[0] = status_word(s); return R1;
    case 16: if (s != TRAN) return refuse(); r[0] = status_word(s) | (arg > 512) << 29; return R1;
    case 17: case 24: {
        if (s != TRAN) return refuse();
        u32 block = m.kind == 2 ? arg : arg / 512;
        r[0] = status_word(s);
        if (m.kind != 2 && arg % 512) r[0] |= 1 << 30;                          // ADDRESS_ERROR
        if (block >= m.blocks) r[0] |= 1u << 31;                                // OUT_OF_RANGE
        if (!(r[0] & 3u << 30)) card.state = index == 17 ? SENDING : RCV;
        return R1;
    } }
    return refuse();
}

// ---- the controller

static u64 clocks(u32 n) { return n * m.clock_ns; }
static void raise(u32 bits) { hc.intr |= bits & hc.shown; }                     // [BCM] IRPT_MASK (SHOWN): a bit that is not let through does not appear in INTERRUPT
static int clock_runs(void) { return hc.c1 & 4 && hc.c1 & 2; }
static void set_clock(void) {
    u32 div = (hc.c1 >> 8 & 255) | (hc.c1 >> 6 & 3) << 8;                       // [BCM] CONTROL1: 10 bits; [HC] 2.2.14: base / (2 * div)
    m.clock_ns = 1000000000.0 / (div ? m.base / (2.0 * div) : m.base);
    if (hc.c1 & 4) {
        double hz = 1e9 / m.clock_ns;
        if (hz > 25e6) RULE("the card clock is %.0f Hz; more than 25 MHz without high speed", hz);
    }
}
static void stable(u32 _) { hc.c1 |= 2; }
static void reset_done(u32 bits) { hc.c1 &= ~bits; }
static void dat_free(u32 bits) { hc.dat_on = 0; raise(bits); }
static void prg_done(u32 bits) { card.state = TRAN; dat_free(bits); }
static void failed(u32 bits, int line) {            // [HC] 3.10.1: after an error the line is reset by the driver. stick: the inhibit bit stays until then
    raise(bits);
    if (!m.stick) { if (line) hc.dat_on = 0; else hc.cmd_on = 0; }
}
static void data_failed(u32 bits) { failed(bits, 1); }
static void data_here(u32 bad) {                    // a block from the card stands in the buffer
    if (card.state == SENDING) card.state = TRAN;
    if (bad) {
        hc.buffer[7] ^= 0x10; hc.bad = 1;           // option: 0: only the error comes, 1: READ_RDY with it, 2: READ_RDY first, and the error when the 16 bits of the checksum are in
        if (m.crc_ready == 2) later(clocks(18), data_failed, DCRC); else failed(DCRC, 1);
        if (!m.crc_ready) return;
    }
    hc.words = 128; hc.reading = 1; raise(READ_RDY);
}
static void written(u32 _) {                        // the block has gone over the wire, the card has checked it
    u32 block = m.kind == 2 ? hc.arg : hc.arg / 512;
    if (!m.kind) { failed(DCRC, 1); return; }       // nobody says "right"
    if (fault("datacrc", 24)) { card.state = TRAN; failed(DCRC, 1); return; }  // [SD] 4.3.4: a block with a wrong checksum is thrown away
    if (fault("wedge", 24)) { card.state = RCV; failed(DCRC, 1); return; }     // the same, and the card waits for CMD12
    if (fault("refused", 24)) {                     // [SD] 4.10.1, ERROR, CC_ERROR, WP_VIOLATION: the block came well, but the card could not keep it. Only its status says so
        card.errors |= 1 << 19; card.state = PRG; later((u64)m.busy_us * 1000, prg_done, DATA_DONE); return;
    }
    memcpy(m.image + (size_t)block * 512, hc.buffer, 512); m.writes++;
    if (journal) { fwrite(&block, 4, 1, journal); fwrite(hc.buffer, 512, 1, journal); fflush(journal); }
    card.state = PRG;
    if (fault("busy", 24)) { later((u64)(134217728.0 * m.clock_ns), data_failed, DTO); return; }               // [LINUX] the timeout counts the card clock: 2 to the 27 of them, minutes
    later((u64)m.busy_us * 1000, prg_done, DATA_DONE);
}
static void room(u32 _) { hc.words = 0; hc.filling = 1; raise(WRITE_RDY); }

static struct { int index, kind; u32 r[4]; } way;   // the command that is on its way
static void command_end(u32 _) {
    u32 cmd = hc.cmd; int want = cmd >> 16 & 3, data = cmd >> 21 & 1;
    if (way.kind == NO) { failed(CTO, 0); if (data && !m.stick) hc.dat_on = 0; return; }                       // [SD] 4.12.4: no answer within 64 clocks
    if (fault("respcrc", way.index)) {
        way.r[0] ^= 0x00100000;                     // a wrong bit on the wire
        if (cmd >> 19 & 1) { failed(CCRC, 0); return; }                         // only seen if the command asks for the check
        printf("note the response to CMD%d had a wrong checksum and was taken: the check (bit 19 of COMMAND) is off\n", way.index);
    }
    if (want) memcpy(hc.resp, way.r, sizeof hc.resp);
    hc.answered = 1; hc.cmd_on = 0; raise(DONE);
    if (want == 3 && !data) later(500000, dat_free, DATA_DONE);                 // [HC] 2.2.17: for a response with busy the end of busy is "data done"
    if (!data) return;
    if (way.r[0] & 3u << 30 || (way.index == 17 && fault("nodata", 17))) { later((u64)(134217728.0 * m.clock_ns), data_failed, DTO); return; }
    if (way.index == 17) {
        memcpy(hc.buffer, m.image + (size_t)(m.kind == 2 ? hc.arg : hc.arg / 512) * 512, 512);
        later((u64)m.access_us * 1000 + clocks(4096 + 18), data_here, fault("datacrc", 17));
    } else later(clocks(8), room, 0);
}
static void start_command(u32 v) {
    int index = v >> 24 & 63, want = v >> 16 & 3, data = v >> 21 & 1, abort = (v >> 22 & 3) == 3;
    static const int fits[] = { [R0] = 0, [R1] = 2, [R1B] = 3, [R2] = 1, [R3] = 2, [R6] = 2, [R7] = 2 };
    if (!clock_runs()) { RULE("CMD%d while the clock is not on or not stable", index); return; }
    if (hc.cmd_on) { RULE("CMD%d while a command is on its way (STATUS bit 0)", index); return; }
    if (hc.dat_on && !abort) { RULE("CMD%d while data is on its way (STATUS bit 1)", index); return; }
    if ((!index || card.state < STBY) && m.clock_ns < 2499.9) RULE("CMD%d with a card clock of %.0f Hz; more than 400000 while the card has no number yet", index, 1e9 / m.clock_ns);      // [SD] 4.2.1
    if (hc.intr) RULE("CMD%d while the bits of what was before still stand in INTERRUPT", index);
    if (data && (hc.blocks & 0x3FF) != 512) RULE("CMD%d with blocks of %u byte", index, hc.blocks & 0x3FF);
    if (data && !!(v & 0x10) != (index == 17)) RULE("CMD%d goes in the wrong direction (bit 4)", index);
    if (!data && (index == 17 || index == 24)) RULE("CMD%d without data (bit 21)", index);
    m.commands++; hc.cmd = v; hc.answered = 0; hc.cmd_on = 1; hc.filling = hc.reading = hc.words = hc.bad = 0;
    if (data || want == 3) hc.dat_on = 1;
    memset(way.r, 0, sizeof way.r); way.index = index; way.kind = card_takes(index, hc.arg, way.r);
    if (way.kind >= 0 && fits[way.kind] != want) RULE("CMD%d asks for a response of kind %d, the card gives kind %d", index, want, fits[way.kind]);
    later(clocks(way.kind == NO ? 48 + 64 : want == 0 ? 48 : want == 1 ? 48 + 8 + 136 : 48 + 8 + 48), command_end, 0);
}
static void wrote(u32 r, u32 v) {
    if (r == DATA) {
        if (!hc.filling || hc.words >= 128) { rule("a word is written to DATA when there is no room (INTERRUPT bit 4)"); return; }
        hc.buffer[hc.words++] = v;
        if (hc.words == 128) { hc.filling = 0; later(clocks(4096 + 26), written, 0); }
        return;                                     // [LINUX] DATA has no trouble with spacing
    }
    int on = !!(hc.c1 & 4); double wait = on ? 2 * m.clock_ns : 10000;          // [LINUX] two clocks of the card; without a clock Linux waits 10 us
    int early = hc.wrote && now - hc.last_write < wait;
    if (early && (on || m.strict_off)) {
        RULE("%s is written less than %s after %s: the write is lost", reg_name(r), on ? "two card clocks" : "10 us (no clock yet)", reg_name(hc.last_reg));
        hc.last_write = now; return;
    }
    hc.wrote = 1; hc.last_write = now; hc.last_reg = r;
    if (hc.c1 >> 24 & 1) { RULE("%s is written while the controller resets", reg_name(r)); return; }
    switch (r) {
    case BLOCKS: if (hc.dat_on) { rule("BLOCKS is written while data is on its way (STATUS bit 1)"); return; } hc.blocks = v; break;
    case ARG: if (hc.cmd_on) { rule("ARGUMENT is written while a command is on its way (STATUS bit 0)"); return; } hc.arg = v; break;
    case CMD: start_command(v); break;
    case INTR: hc.intr &= ~v; break;                // write 1 to clear
    case SHOWN: hc.shown = v; break;
    case CONTROL0: hc.c0 = v; if (v & 0x22) rule("CONTROL0 sets a wide bus; the model knows one data line"); break;
    case CONTROL1: {
        u32 old = hc.c1;
        if (v >> 24 & 1) {                          // SRST_HC: everything as after power on
            u64 last = hc.last_write; memset(soon, 0, sizeof soon); memset(&hc, 0, sizeof hc); hc.wrote = 1; hc.last_write = last; hc.last_reg = r;
            hc.c1 = 1 << 24; later((u64)m.reset_us * 1000, reset_done, 1 << 24); return;
        }
        if ((v ^ old) & 0xFFC0 && old & 4 && v & 4) rule("the clock is changed while the card gets it (CONTROL1 bit 2)");            // [HC] 3.2.3
        hc.c1 = (v & ~2u) | (old & 2);
        if (!(v & 1)) hc.c1 &= ~2u;
        else if (!(old & 1) || (v ^ old) & 0xFFC0) { hc.c1 &= ~2u; never(stable); later(100000, stable, 0); }                         // [HC] 2.2.14: up to 150 ms
        if (v & 4 && !(old & 4)) { hc.clock_since = now; if (!(hc.c1 & 2)) rule("the clock goes to the card before it is stable (CONTROL1 bit 1)"); }
        set_clock();
        if (v >> 25 & 1) { hc.cmd_on = 0; never(command_end); hc.intr &= ~DONE; later(10000, reset_done, 1 << 25); }                  // [HC] 2.2.16
        if (v >> 26 & 1) { hc.dat_on = 0; hc.words = hc.filling = hc.reading = 0; hc.intr &= ~(DATA_DONE | WRITE_RDY | READ_RDY); never(data_here); never(written); never(room); never(dat_free); never(data_failed);
            later(10000, reset_done, 1 << 26); }
        break;
    } }
}
static u32 reads(u32 r) {
    switch (r) {
    case BLOCKS: return hc.blocks;
    case ARG: return hc.arg;
    case CMD: return hc.cmd;
    case RESP: if (!hc.answered && hc.cmd_on && !(hc.intr & ERR << 1)) { if (hc.cmd >> 16 & 3 && !(hc.intr >> 16)) rule("RESPONSE is read before the response is there"); } return hc.resp[0];
    case RESP + 4: case RESP + 8: case RESP + 12: return hc.resp[(r - RESP) / 4];
    case DATA:
        if (!hc.reading || !hc.words) { rule("a word is read from DATA when none is there (INTERRUPT bit 5)"); return 0xDEADBEEF; }
        { u32 v = hc.buffer[128 - hc.words]; if (!--hc.words) { hc.reading = 0; if (!hc.bad) later(clocks(4), dat_free, DATA_DONE); } return v; }
    case STATUS: return hc.cmd_on | hc.dat_on << 1 | hc.dat_on << 2 | (card.state == PRG ? 0 : 0xF << 20);
    case CONTROL0: return hc.c0;
    case CONTROL1: return hc.c1;
    case INTR: return hc.intr | (hc.intr >> 16 ? ERR : 0);
    case SHOWN: return hc.shown;
    }
    return 0;
}

// ---- how the program touches the registers. The compiler calls us BEFORE every volatile read and write (-fsanitize=thread with
// "distinguish volatile"; its own runtime is not linked). A read finds the value we put there; a write is looked at when the next one comes

static u32 *open_write; static u64 polls, last_change; static u32 waits_for;
static void finish(void) { if (open_write) { u32 a = (open_write - regs) * 4; open_write = 0; if (a >= EMMC_AT && a < EMMC_AT + 0x100) wrote(a - EMMC_AT, regs[a / 4]); } }
static void end(const char *why) {
    printf("hang %s: it waits for %s; the last command was CMD%u, STATUS %08x, INTERRUPT %08x\n", why, waits_for ? reg_name(waits_for) : "the time", hc.cmd >> 24 & 63, reads(STATUS), reads(INTR));
    m.hung = 1; longjmp(stopped, 1);
}
static void tick(int calm) {                        // 100 ns for one access. Who only looks and waits, sees time go faster and faster
    finish();
    if (calm) polls++; else polls = 0, last_change = now;
    now += polls < 64 ? 100 : polls < 20000 ? 1000 : polls < 200000 ? 10000 : 100000;
    happen();
    if (now - last_change > (u64)m.patience * 1000000000) end("nothing but looking for a long time");
    if (now - m.begun > (u64)m.limit * 1000000000) end("it never comes to an end");
}
static int ours(void *p) { return (u32 *)p >= regs && (u32 *)p < regs + REGS; }
void __tsan_volatile_read4(void *p) {
    if (!ours(p)) return;
    u32 a = ((u32 *)p - regs) * 4;
    if (a < EMMC_AT || a >= EMMC_AT + 0x100) { tick(1); if (a == TIMER_AT + 4) regs[a / 4] = now / 1000; return; }
    tick(a - EMMC_AT != DATA);
    waits_for = a - EMMC_AT; regs[a / 4] = reads(a - EMMC_AT);
}
void __tsan_volatile_write4(void *p) { if (ours(p)) { tick(0); open_write = p; } }
void __tsan_init(void) {}
void __tsan_func_entry(void *p) {} void __tsan_func_exit(void) {}
#define NOT_ASKED(n) void __tsan_read##n(void *p) {} void __tsan_write##n(void *p) {} void __tsan_read_write##n(void *p) {} \
    void __tsan_unaligned_read##n(void *p) {} void __tsan_unaligned_write##n(void *p) {} void __tsan_unaligned_read_write##n(void *p) {}
NOT_ASKED(1) NOT_ASKED(2) NOT_ASKED(4) NOT_ASKED(8) NOT_ASKED(16)
void *__tsan_memcpy(void *a, const void *b, size_t n) { return memcpy(a, b, n); }
void *__tsan_memmove(void *a, const void *b, size_t n) { return memmove(a, b, n); }
void *__tsan_memset(void *a, int b, size_t n) { return memset(a, b, n); }

void model_start(const char *log) {
    m.clock_ns = 2500;
    if (log) journal = fopen(log, "wb");
    if (m.kind == 0 || m.cold) card.state = IDLE;
    regs[(GPIO_AT + 12) / 4] = 7u << 12 | 7 << 15 | 7 << 18 | 7 << 21 | 7 << 24 | 7 << 27;       // as the firmware of a Pi 3 leaves them: WiFi chip on ALT3 (EMMC),
    regs[(GPIO_AT + 16) / 4] = 4 << 24 | 4 << 27; regs[(GPIO_AT + 20) / 4] = 4 | 4 << 3 | 4 << 6 | 4 << 9;      // the card on ALT0 (the other controller)
}
void model_rest(void) { finish(); polls = 0; last_change = now; }
unsigned long long model_time(void) { return now; }
int model_seen(int command) { return seen[command]; }
