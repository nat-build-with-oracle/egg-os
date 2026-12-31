// 00: what is this board, and what of it works? One screen, for one photo. It only reads: nothing is written to the card
// Every wait ends. The headers for the card and for USB wait as long as it takes, so these two parts run as a task of their own,
// as in 15-scheduler.c: the timer stops a task whose time is over, or that touched an address where nothing answers, and the rest goes on
#include "pi.h"
#include "irq.h"
#include "screen.h"

// ---- time, from the counter of the ARM cores. The system timer is one of the things we test

static u64 us(void) {
    u64 f, n; __asm__ volatile("mrs %0, cntfrq_el0\n isb\n mrs %1, cntpct_el0" : "=r"(f), "=r"(n));
    return f ? n * 1000000 / f : n / 19;            // a firmware that does not say: the crystal of the board has 19.2 MHz
}

// ---- a line of the report, on the screen and on the serial line. Letters of 16 x 16 pixels, 43 in a line, 29 lines:
// for a photo they need some room, so this program asks for a picture of 720 x 540

enum { WIDE = 720, TALL = 540, LEFT = 16, TOP = 9, ACROSS = 43, LINES = 29, STEP = 18, GREEN = 0x60E080, AMBER = 0xFFC020 };
enum { OK, NOT, MORE };                             // how a line begins. MORE: with nothing, it belongs to the one before
static int no_picture, no_serial;
static u32 line = 1; static char words[80]; static u32 length;

static void send(char c) {
    u64 begin = us();
    while (!no_serial && REG(UART + 0x18) & 1 << 5) if (us() - begin > 100000) no_serial = 1;       // full, and it stays full
    if (!no_serial) REG(UART) = c;
}
static void sends(const char *s) { while (*s) send(*s++); }
static void draw(const char *s, u32 across, u32 down, u32 colour) {         // each pixel of the font becomes 2 x 2
    if (no_picture || down >= LINES) return;
    for (; *s && across < ACROSS; s++, across++)
        for (u32 y = 0; y < 16; y++)
            for (u32 x = 0; x < 16; x++)
                REG(base + (TOP + down * STEP + y) * pitch + (LEFT + across * 16 + x) * 4) = font[*s - ' '][y / 2] >> x / 2 & 1 ? colour : GROUND;
}
static void add(const char *s) { while (*s && length < sizeof words - 1) { words[length++] = *s >= ' ' && *s <= '~' ? *s : '?'; s++; } words[length] = 0; }
static void add_number(u64 n) { if (n > 9) add_number(n / 10); add((char[]){ '0' + n % 10, 0 }); }
static void add_tenth(u64 n) { add_number(n / 10); add("."); add_number(n % 10); }         // 1003 is 100.3
static void add_hex(u64 v, int digits) { while (digits--) add((char[]){ "0123456789abcdef"[v >> (digits * 4) & 15], 0 }); }

static void begin(const char *name) {               // first the name alone: if the board stands still now, the photo shows where
    draw(name, 0, line, INK); draw("...", 7, line, AMBER);
    for (int i = 0, over = 0; i < 7; i++) { over = over || !name[i]; send(over ? ' ' : name[i]); }
    length = 0; words[0] = 0;
}
static void end(int how) {                          // what add() has collected is the rest of the line
    const char *first = how == OK ? "OK  " : how == NOT ? "NOT " : "    ";
    sends(first); sends(words); send('\n');
    while (length < ACROSS - 11) add(" ");          // over what stood there
    draw(first, 7, line, how == OK ? GREEN : AMBER); draw(words, 11, line, how == NOT ? AMBER : INK);
    line++;
}
static void say_line(const char *s) { draw(s, 0, line++, INK); sends(s); send('\n'); }

// ---- the firmware, asked through the mailbox

static int no_firmware;
// Two mailboxes: number 1 takes our requests (0x20, its status at 0x38), number 0 has the answers (0x00, its status at 0x18)
static int mail(volatile u32 *m) {                  // 1: it has answered this request
    u32 mine = (u32)(u64)m | 8; u64 begin = us();
    if (no_firmware) return 0;                      // we have waited once, that is enough
    while (REG(MAILBOX + 0x38) & 0x80000000) if (us() - begin > 1000000) { no_firmware = 1; return 0; }
    REG(MAILBOX + 0x20) = mine;
    for (;;) {
        if (!(REG(MAILBOX + 0x18) & 0x40000000) && REG(MAILBOX) == mine) return m[1] == 0x80000000;       // another answer is not ours
        if (us() - begin > 1000000) { no_firmware = 1; return 0; }
    }
}
static u32 got[2];                                  // the two words of the last answer
static int answered(u32 tag, u32 what) {            // a question with one number
    static volatile u32 m[8] BUFFER;
    m[0] = sizeof m; m[1] = 0; m[2] = tag; m[3] = 8; m[4] = 0; m[5] = what; m[6] = 0; m[7] = 0;
    int ok = mail(m) && m[4] >> 31 && m[4] << 1;    // it knows this question, and there is something in the answer
    got[0] = m[5]; got[1] = m[6]; return ok;
}
static int firmware(u32 tag, u32 what) {            // the same; with no answer the reason stands in the line now
    int ok = answered(tag, what);
    if (!ok) add(no_firmware ? "the firmware is silent" : "the firmware does not say");
    return ok;
}

// ---- parts with a time limit

enum { FINISHED, LATE, FAULT, UNTRIED };
static struct { u64 stack[2048] BUFFER; } other;    // the stack of the part
static u64 *main_sp, *part_sp, limit;
static volatile u32 ticks, ended, broke, where; static volatile enum { IDLE, WANTED, RUNNING } state;
static int ticking;                                 // the timer interrupt has been seen

u64 *irq(u64 *sp) {                                 // a hundred times a second. It says on which stack to go on
    timer_again(100); ticks++;
    if (state == WANTED) { state = RUNNING; main_sp = sp; return part_sp; }
    if (state == RUNNING && (ended || us() > limit)) { state = IDLE; return main_sp; }      // the part is never started again
    return sp;
}
static void park(void) { ended = 1; for (;;) __asm__ volatile("wfi"); }
__attribute__((weak)) void fault(u64 *saved, u64 what, u64 address) {      // an instruction could not be done. weak: irq.h says so, too
    if (state == RUNNING) { broke = what >> 26; where = address; saved[31] = (u64)park; return; }       // [31]: where it goes on
    begin("fault"); add("class "); add_number(what >> 26); add(" at "); add_hex(address, 8); end(NOT);  // in the report itself
    for (;;) {}
}
static int run(void (*part)(void), u32 ms) {
    if (!ticking) return UNTRIED;                   // nothing would stop it
    u64 *sp = other.stack + 2048 - 34;              // as if it had been stopped before its first instruction
    sp[30] = (u64)park;                             // x30: where it returns to
    sp[31] = (u64)part; sp[32] = 0x345;             // ELR; SPSR: EL1, interrupts welcome
    part_sp = sp; ended = broke = 0; limit = us() + ms * 1000;
    __asm__ volatile("" ::: "memory");
    state = WANTED;
    while (state != IDLE) __asm__ volatile("wfi" ::: "memory");
    return broke ? FAULT : ended ? FINISHED : LATE;
}
static void why_not(int how) {                      // the reason for a part that did not get to its end
    if (how == UNTRIED) add("not tried without a timer");
    if (how == FAULT) { add("fault "); add_number(broke); add(" at "); add_hex(where, 8); }
}

// ---- USB. usb.h tells what it finds letter by letter: we keep that, and ask each device ourselves

static volatile char heard[800]; static volatile u32 heard_n;
static void keep(char c) { if (heard_n < sizeof heard - 1) heard[heard_n++] = c; }
#define put keep
#define print_char(c) (void)0
#include "usb.h"
#undef put
#undef print_char

static volatile struct found { u8 used, answers, parent, port, class, protocol, speed; u16 vendor, product; } found[DEVICES];
static volatile u32 founds;

static void usb_part(void) {
    usb_on();
    for (u32 quiet = micros(); micros() - quiet < 2500000; ) {              // until nothing new has come for a while
        root_port();
        for (struct device *d = devices; d < devices + DEVICES; d++) {
            if (!d->used) continue;
            if (d->fresh) { d->fresh = 0; quiet = micros(); }
            if (d->kind != HUB || !d->ep || (int)(micros() - d->next) < 0) continue;
            d->next = micros() + d->every; hub_changes(d);
        }
    }
    for (struct device *d = devices; d < devices + DEVICES; d++) {
        if (!d->used) continue;
        static u8 b[18]; volatile struct found *f = &found[d - devices];    // by its address, so a hub can be looked up
        f->parent = d->parent; f->port = d->port; f->speed = d->speed;
        if (request(d, 0x80, 6, 0x100, 0, b, 18) == 18) {                   // the device descriptor. Its serial number is not asked for
            f->vendor = b[8] | b[9] << 8; f->product = b[10] | b[11] << 8; f->class = b[4]; f->protocol = 0; f->answers = 1;
            if (!b[4] && request(d, 0x80, 6, 0x200, 0, b, 18) == 18) { f->class = b[14]; f->protocol = b[16]; }     // 0: its first interface says it
        }
        f->used = 1; founds++;
    }
}
static u32 add_way(char *way, u32 parent, u32 port) {        // 1.2 = port 2 of the hub at port 1
    u32 n = parent ? add_way(way, found[parent - 1].parent, found[parent - 1].port) : 0;
    if (n && n < 7) way[n++] = '.';
    if (port > 9 && n < 7) way[n++] = '1';
    if (n < 7) way[n++] = '0' + port % 10;
    way[n] = 0; return n;
}
static int hub_inside;                              // a B has a hub on the board, with the LAN chip behind it. Something has to answer there
static void usb_lines(void) {
    enum { ROOM = 5 };                              // lines on the screen; the serial line gets all
    static char told[800]; u32 lines = 0, n = heard_n; int bad = 0;
    begin("usb");
    int how = run(usb_part, 25000);
    n = heard_n; for (u32 i = 0; i < n; i++) told[i] = heard[i];            // complaints of usb.h, such as "port 1.2 does not answer"
    for (char *s = told, *from = told; *s; s++) {
        if (*s != '\n') continue;
        *s = 0; int news = 1;
        for (char *c = from; *c; c++) if (*c == ':') news = 0;              // a device that it found: we have that ourselves
        if (s - from > 5 && s[-1] == 'e' && s[-4] == 'g') news = 0;         // "gone"
        if (news) bad++; else for (; from < s; from++) *from = 0;
        from = s + 1;
    }
    if (how == LATE) add("not finished in 25 s"); else why_not(how);
    if (how == FINISHED) {
        if (founds) { add_number(founds); add(founds == 1 ? " device" : " devices"); }
        else { add(bad ? "nothing that answers" : hub_inside ? "not even the hub of this board" : "nothing is plugged in"); bad |= hub_inside; }
    }
    end(how != FINISHED || bad ? NOT : OK);
    u32 first = line;
    for (u32 i = 0; i < DEVICES; i++) {
        volatile struct found *f = &found[i]; char way[8];
        if (!f->used) continue;
        add_way(way, f->parent, f->port);
        if (lines++ == ROOM) line = LINES;          // a line outside of the screen is not drawn
        begin(way);
        if (f->answers) {
            add_hex(f->vendor, 4); add(":"); add_hex(f->product, 4); add(" class "); add_hex(f->class, 2);
            add(f->speed == HIGH ? " high" : f->speed == LOW ? " low" : " full");
            add(f->class == 9 ? " hub" : f->class == 3 && f->protocol == 1 ? " kbd" : f->class == 3 && f->protocol == 2 ? " mouse" : "");
        } else add("does not say what it is");
        end(MORE);
    }
    const char *before = "";
    for (char *s = told; s < told + n; s++) {       // the complaints, each once
        if (!*s) continue;
        int same = 1; for (u32 i = 0; same && (s[i] || before[i]); i++) same = s[i] == before[i];
        if (!same) { if (lines++ == ROOM) line = LINES; begin(""); add(s); end(NOT); before = s; }
        while (*s) s++;
    }
    if (lines > ROOM) { line = first + ROOM - 1; draw("       and more, see the serial line       ", 0, line++, AMBER); }
}

// ---- the SD card. sd.h can write, too: nothing here calls that, and the proof in pi.py looks for it in the finished program

#include "fat.h"
static volatile struct { u32 steps, big, last, bare, type, first, blocks; char name[12]; } card;

static int went_well(u32 command) { return COMMAND >> 24 == command && !(SD_INTERRUPT & 0x8000); }     // the last command was this one, no error
static void card_part(void) {
    sd_on();
    if (!went_well(16) || (RESPONSE >> 9 & 15) != 4) return;                // CMD16 is the last of sd_on. 4: chosen, ready for data
    card.big = unit == 1; card.steps = 1;
}
static int is_label(const struct entry *e, const char *_) { return !e->name[0] || ((e->kind & 0x1F) == 8 && (u8)e->name[0] != 0xE5); }     // or the end
static void read_part(void) {
    sd_read(0, shelf);
    if (!went_well(17)) return;
    card.last = shelf[510] << 8 | shelf[511]; card.type = shelf[450]; card.first = four(shelf + 454); card.blocks = four(shelf + 458);
    card.bare = shelf[82] == 'F' && shelf[83] == 'A' && shelf[84] == 'T';   // a file system with no table before it
    card.steps = 2;
    if (card.last != 0x55AA || card.bare || (card.type != 0x0B && card.type != 0x0C)) return;
    if (!fat_on() || two(shelf + 22) || two(shelf + 510) != 0xAA55) return; // byte 22 is not 0: FAT16
    card.steps = 3;
    struct entry *e = look(is_label, 0);
    if (e && e->name[0]) for (int i = 0; i < 11; i++) card.name[i] = e->name[i];
    card.steps = 4;
}
static void card_lines(void) {
    begin("card");
    int how = run(card_part, 5000);
    if (card.steps) {
        add(card.big ? "SDHC or SDXC" : "SDSC up to 2 GB");
        if (answered(0x30002, 1)) { add(", EMMC "); add_number(got[1] / 1000000); add(" MHz"); }
    } else if (how == UNTRIED || how == FAULT) why_not(how);
    else { add("no card or no answer, CMD"); add_number(COMMAND >> 24 & 63); }
    end(card.steps ? OK : NOT);

    begin("block0");
    if (card.steps) how = run(read_part, 10000);
    if (card.steps >= 2) { add("ends with "); add_hex(card.last >> 8, 2); add(" "); add_hex(card.last & 255, 2); if (card.last != 0x55AA) add(", not 55 aa"); }
    else if (card.steps && how == FAULT) why_not(how);
    else add(card.steps ? "the card does not send it" : "not read");
    end(card.steps >= 2 && card.last == 0x55AA ? OK : NOT);

    int table = card.steps >= 2 && card.last == 0x55AA, good = table && !card.bare && (card.type == 0x0B || card.type == 0x0C);
    begin("part1");
    if (!table) add("not read");
    else if (card.bare) add("no table, FAT without MBR");
    else if (!card.type) add("there is no partition 1");
    else {
        add("type "); add_hex(card.type, 2);
        if (good) { add(", "); add_number(card.blocks / 2048); add(" MB at "); add_number(card.first); }
        else add(card.type == 0xEE ? ": GPT, we need MBR" : " is not FAT32");
    }
    end(good ? OK : NOT);

    begin("FAT32");
    if (card.steps == 4) {
        char name[12]; for (int i = 0; i < 12; i++) name[i] = card.name[i];
        for (int i = 10; i >= 0 && name[i] == ' '; i--) name[i] = 0;
        add(name[0] ? "name " : "it has no name"); add(name);
    } else add(!good ? "not read" : card.steps == 3 ? "root directory not read" : "its first block is not right");
    end(card.steps == 4 ? OK : NOT);
}

// ---- the report

static u32 level(void) { u64 l; __asm__ volatile("mrs %0, CurrentEL" : "=r"(l)); return l >> 2; }
static u32 power_on(void) {                         // seconds; the system timer has counted since the power came
    u32 high, low;
    do { high = REG(0x3F003008); low = micros(); } while (high != REG(0x3F003008));
    return ((u64)high << 32 | low) / 1000000;
}
static void start_screen(void) {                    // what screen_on() does, with a limit
    ask[5] = ask[10] = WIDE; ask[6] = ask[11] = TALL;
    int ok = mail(ask);
    base = ask[23] & 0x3FFFFFFF; pitch = ask[28];
    no_picture = !ok || !base || pitch < WIDE * 4 || ask[10] < WIDE || ask[11] < TALL || ask[15] != 32;
    if (!no_picture) box(0, 0, WIDE, TALL, GROUND);
}
static void board_line(void) {                      // the parts of the code: "Raspberry Pi revision codes" in the documentation of Raspberry Pi
    static const struct { u8 type, hub; const char *name; } boards[] = { { 0x04, 1, "Pi 2 B" }, { 0x08, 1, "Pi 3 B" }, { 0x0D, 1, "Pi 3 B+" }, { 0x0E, 0, "Pi 3 A+" }, { 0x0A, 0, "CM3" }, { 0x10, 0, "CM3+" }, { 0x12, 0, "Zero 2 W" } };
    int known = 0;
    begin("board");
    if (firmware(0x10002, 0)) {
        u32 code = got[0]; add_hex(code & 0xFFFFFF, 6); add(" ");
        for (u32 i = 0; i < sizeof boards / sizeof *boards; i++)
            if (code >> 23 & 1 && (code >> 12 & 15) == 2 && (code >> 4 & 255) == boards[i].type) { known = 1; add(boards[i].name); add(" 1."); add_number(code & 15); hub_inside = boards[i].hub; }     // 2: BCM2837
        if (!known) add("is no Pi 3 we know");
    }
    end(known ? OK : NOT);
}
static void clock_line(void) {
    static const char *names[] = { "ARM ", " core ", " uart " }; static const u8 numbers[] = { 3, 4, 2 }; int ok = 1;
    begin("clock");
    for (int i = 0; ok && i < 3; i++) if ((ok = firmware(0x30002, numbers[i]))) { add(names[i]); add_number(got[1] / 1000000); }
    if (ok) add(" MHz");
    end(ok ? OK : NOT);
}
static void colour_lines(void) {
    static const struct { const char *name; u32 colour; } squares[] = { { "RED", 0xD00000 }, { "GREEN", 0x008000 }, { "BLUE", 0x0000D0 } };
    if (!no_picture) for (u32 i = 0; i < 3; i++) {
        u32 x = LEFT + (7 + i * 10) * 16, y = TOP + line * STEP, column = 7 + i * 10 + 2;
        box(x, y, 152, 32, squares[i].colour);
        for (const char *s = squares[i].name; *s; s++, column++)            // the name in it, half a line lower
            for (u32 v = 0; v < 16; v++) for (u32 h = 0; h < 16; h++)
                if (font[*s - ' '][v / 2] >> h / 2 & 1) REG(base + (y + 8 + v) * pitch + (LEFT + column * 16 + h) * 4) = INK;
    }
    draw("colour", 0, line, INK); line += 2;
    sends("colour     three squares: is each name right?\n");
}
static void timer_lines(void) {
    begin("timer");
    u64 from, arm = 0, system = 0; int good = 0;
    for (int i = 0; i < 3 && !good; i++) {          // again, should something have come between two of these reads
        u32 before = micros(); from = us();
        while (us() - from < 100000) {}
        system = (u32)(micros() - before); arm = us() - from;
        good = system * 100 > arm * 99 && system * 100 < arm * 101;
    }
    if (system) { add("system "); add_tenth(system / 100); add(" ms, ARM "); add_tenth(arm / 100); add(" ms"); } else add("the system timer stands");
    end(good ? OK : NOT);

    begin("ticks");
    u64 f; __asm__("mrs %0, cntfrq_el0" : "=r"(f));
    if (level() == 1 && f) {
        REG(0x3F00B21C) = REG(0x3F00B220) = REG(0x3F00B224) = ~0u;          // whatever a boot loader has left on
        timer_on(100); irq_on();
        from = us(); while (ticks < 10 && us() - from < 1000000) {}
        ticking = ticks >= 10;
    }
    if (ticking) { add("10 interrupts in "); add_tenth((us() - from) / 100); add(" ms"); } else add("no timer interrupt"); end(ticking ? OK : NOT);
}
static void power_lines(void) {
    begin("heat"); int ok = firmware(0x30006, 0);
    if (ok) { add_tenth(got[1] / 100); add(" C"); if (got[1] >= 80000) add(", too hot"); }
    end(ok && got[1] < 80000 ? OK : NOT);
    begin("power"); ok = firmware(0x30046, 0); u32 s = got[0];              // bit 0 to 3: now; bit 16 to 19: at some time since power on
    if (ok) { add(s & 1 ? "5 V too low now" : s >> 16 & 1 ? "5 V was too low" : "5 V never too low"); if (s) { add(", "); add_hex(s, 5); } }
    end(ok && !(s & 0x10001) ? OK : NOT);
    begin("speed");
    if (!ok) add("the firmware does not say");
    else add(s & 0xE ? "the ARM is slowed down now" : s & 0xE0000 ? "the ARM was slowed down" : "never slowed down");
    end(ok && !(s & 0xE000E) ? OK : NOT);
}

void main(void) {
    static const char *last[] = { "Post a photo of this screen:", "github.com/nat-build-with-oracle/", "egg-os/issues/1" };
    u32 at_start = level(); u64 here;
    __asm__("adr %0, _start" : "=r"(here));
    if (at_start == 2) to_el1();
    uart_on(); start_screen();
    line = LINES - 3; if (!no_picture) for (int i = 0; i < 3; i++) draw(last[i], 0, line + i, INK);       // already now, should the rest stand still
    line = 0; say_line("EGG OS v4  CHECK 1"); say_line("Reads only. Writes nothing to the card");

    begin("start"); add("EL"); add_number(at_start); add(", now EL"); add_number(level()); add(", at "); add_hex(here, 5);
    end(at_start == 2 && here == 0x80000 ? OK : NOT);
    board_line();
    begin("memory"); int ok = firmware(0x10005, 0);
    if (ok) { add_number(got[1] >> 20); add(" MB for the ARM"); }
    end(ok ? OK : NOT);
    clock_line();
    begin("screen");
    if (no_picture) add(no_firmware ? "the firmware is silent" : "not the picture we asked for");
    else { add_hex(base, 8); add(" pitch "); add_number(pitch); if (ask[19]) add(", BGR"); }
    end(no_picture || ask[19] ? NOT : OK);
    colour_lines();
    timer_lines();
    card_lines();
    usb_lines();
    power_lines();                                  // after the work, and with everything at the USB switched on
    begin("serial"); add(no_serial ? "the UART does not send" : "the UART sends, GPIO 14"); end(no_serial ? NOT : OK);

    u32 took = power_on(), now = took;
    begin("time"); add_number(took); add(" s since power on"); end(OK); line--;
    for (int i = 0; i < 3; i++) { sends(last[i]); send('\n'); }
    for (;;) {                                      // the seconds go on, so one sees that the kernel is alive
        if (power_on() == now) continue;
        now = power_on(); length = 0; words[0] = 0;
        add_number(now); add(" s since power on"); draw(words, 11, line, INK);
    }
}
