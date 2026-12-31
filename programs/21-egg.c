// 21: OS v4, the parts in one kernel. EL1, MMU and caches, keyboard by interrupt, tasks that are stopped by the timer,
// files on the card, and programs from the card that run in EL0, each in an address space of its own
#include "pi.h"

// ---- the screen. The shell, the clock and the programs share it, so no interrupt may come while one of them writes

static u64 irq_off(void) { u64 was; __asm__ volatile("mrs %0, daif\n msr daifset, #2" : "=r"(was) :: "memory"); return was; }
static void irq_back(u64 was) { __asm__ volatile("msr daif, %0" :: "r"(was) : "memory"); }      // as it was before, so these can be nested

#define print_char   bare_char          // screen.h's own functions get other names, and the ones below take their place
#define print        bare_print
#define print_number bare_number
#define clear        bare_clear
#include "screen.h"
#undef print_char
#undef print
#undef print_number
#undef clear

static void print_char(char c) { u64 was = irq_off(); bare_char(c); irq_back(was); }           // cursor and picture change together
static void print(const char *s) { while (*s) print_char(*s++); }
static void print_number(u32 n) { if (n > 9) print_number(n / 10); print_char('0' + n % 10); }
static void print_hex(u64 v, int digits) { while (digits--) print_char("0123456789abcdef"[v >> (digits * 4) & 15]); }
static void clear(void) { u64 was = irq_off(); bare_clear(); irq_back(was); }

// ---- the keyboard. The interrupt puts letters into a ring, the shell takes them out

static volatile char ring[256]; static volatile u32 put_at, take_at;

static void read_line(char *line, u32 room) {          // as in line.h, but the letters come from the ring
    u32 n = 0;
    for (;;) {
        while (take_at == put_at) __asm__ volatile("wfi");                  // nothing typed: sleep until an interrupt
        char c = ring[take_at % sizeof ring]; take_at++;
        if (c == '\r' || c == '\n') break;
        if (c == 127 || c == '\b') { if (n) { n--; print("\b"); } }
        else if (c >= ' ' && c <= '~' && n < room - 1) { line[n++] = c; print_char(c); }
    }
    line[n] = 0; print("\n");
}

#include "shell.h"
#include "fat.h"
#include "mmu-irq.h"

// ---- tasks. 0 is the shell, 1 the clock, 2 a program from the card

enum { SHELL, CLOCK, PROGRAM, TASKS };
enum { NONE, READY, ENDED, STOPPED, CUT };              // ENDED: it asked for it. STOPPED: a fault. CUT: Ctrl-C
struct task {
    u64 *sp;                                            // its registers lie on its stack while it waits
    u64 sp_el0, *space;                                 // for EL0: its stack, and its first table
    volatile int state;                                 // changed by interrupts, so read it anew every time
    u64 why, where;                                     // of the fault that stopped it
    u64 stack[512] BUFFER;                              // the stack of the kernel for this task
};
static struct task tasks[TASKS]; static int now;

static void create(struct task *t, u64 first, u64 state_of_cpu, u64 *space) {
    u64 *sp = t->stack + 512 - 34;                      // as if it had been stopped before its first instruction
    for (int i = 0; i < 34; i++) sp[i] = 0;             // no registers left over from another one
    sp[31] = first;                                     // ELR: where it goes on
    sp[32] = state_of_cpu;                              // SPSR: 0x345 is EL1, 0x340 is EL0, both with interrupts welcome
    t->sp = sp; t->space = space; t->state = READY;
}
static void use_space(u64 *space) {                     // another first table: forget what the TLB knows
    __asm__ volatile("msr ttbr0_el1, %0\n isb\n tlbi vmalle1\n dsb nsh\n isb" :: "r"(space) : "memory");
}
static u64 *schedule(u64 *sp) {                         // round-robin over the tasks that are ready
    struct task *old = &tasks[now];
    old->sp = sp;
    __asm__ volatile("mrs %0, sp_el0" : "=r"(old->sp_el0));
    do now = (now + 1) % TASKS; while (tasks[now].state != READY);          // the shell is always ready
    __asm__ volatile("msr sp_el0, %0" :: "r"(tasks[now].sp_el0));
    if (tasks[now].space != old->space) use_space(tasks[now].space);
    return tasks[now].sp;
}
u64 *irq(u64 *sp) {
    u32 who = REG(0x40000060);                          // core 0: bit 1 = its timer, bit 8 = a device
    if (who & 1 << 8)
        while (!(REG(UART + 0x18) & 1 << 4)) {          // until the RX FIFO is empty
            char c = REG(UART);
            if (c == 3 && tasks[PROGRAM].state == READY) tasks[PROGRAM].state = CUT;            // Ctrl-C
            else if (put_at - take_at < sizeof ring) { ring[put_at % sizeof ring] = c; put_at++; }
        }
    if (who & 1 << 1) timer_again(100);                 // the next one in 10 ms
    return who & 1 << 1 || tasks[now].state != READY ? schedule(sp) : sp;
}

// ---- the clock: the time since the start, top right. This board has no clock that knows the date

static void clock_task(void) {
    for (;;) {
        u64 ticks, per_second;
        __asm__ volatile("mrs %0, cntpct_el0\n mrs %1, cntfrq_el0" : "=r"(ticks), "=r"(per_second));
        u32 s = ticks / per_second, part[3] = { s / 3600 % 100, s / 60 % 60, s % 60 };
        u64 was = irq_off();                            // not in the middle of a scroll, and no scroll in the middle of this
        for (int i = 0; i < 8; i++)
            draw_char(i % 3 == 2 ? ':' : '0' + (i % 3 ? part[i / 3] % 10 : part[i / 3] / 10), COLUMNS - 8 + i, 0);
        irq_back(was);
        __asm__ volatile("wfi");
    }
}

// ---- a program from the card, in EL0

#define PROGRAM_AT 0x80000000UL                         // where every program sees itself: the third GB, l1[2]
#define STACK_TOP  (PROGRAM_AT + 0x200000)              // its stack is the last page of the same 2 MB
#define XN         (3UL << 53)                          // no instructions from here, in EL1 and in EL0
enum { MOST = 16 };                                     // pages of a program: 64 KB
static u64 owned[MOST + 4]; static u32 owns, pages;     // every page of the program, and how many hold the file

static u64 take(void) { return owned[owns++] = page_alloc(); }          // 512 pages and one program: there is always one

static u64 *space_for(const u8 *image, u32 size) {
    u64 *first = (u64 *)take(), *second = (u64 *)take(), *third = (u64 *)take();
    first[0] = l1[0]; first[1] = l1[1];                 // the kernel is in every space, and EL0 may not touch it
    first[2] = (u64)second | TABLE; second[0] = (u64)third | TABLE;
    pages = (size + 4095) / 4096;
    for (u32 n = 0; n < pages; n++) {
        u64 page = take();
        for (u32 i = 0; i < 4096 && n * 4096 + i < size; i++) ((u8 *)page)[i] = image[n * 4096 + i];
        for (u32 i = 0; i < 4096; i += 64) __asm__ volatile("dc cvau, %0" :: "r"(page + i));    // out of the data cache,
        third[n] = page | USED | PAGE | RAM | USER;
    }
    __asm__ volatile("dsb ish\n ic iallu\n dsb ish\n isb");             // so that instructions are read anew
    third[511] = take() | USED | PAGE | RAM | USER | XN;
    __asm__ volatile("dsb ish");                        // the tables are in memory before the CPU walks them
    return first;
}
static int its_own(u64 a) {                             // may the program read this address itself?
    return (a >= PROGRAM_AT && a < PROGRAM_AT + pages * 4096) || (a >= STACK_TOP - 4096 && a < STACK_TOP);
}
static void park(void) { for (;;) __asm__ volatile("wfi"); }            // a finished task waits here until the timer takes the CPU

void fault(u64 *x, u64 why, u64 where) {                // svc and faults, from EL0 and from EL1. Interrupts are held back here
    if (x[32] & 0xF) {                                  // it came from EL1: the kernel itself is wrong
        print("kernel fault, class "); print_hex(why >> 26, 2); print(" at "); print_hex(where, 8); print("\n");
        for (;;) __asm__("wfe");
    }
    if (why >> 26 == 0x15 && x[8] == 1) {               // system call 1: print the text at x0
        u64 a = x[0]; x[0] = -1;                        // the answer, if it is not the program's own memory
        for (u32 n = 0; n < 4096 && its_own(a + n); n++) {
            char c = *(const char *)(a + n);
            if (!c) { x[0] = 0; break; }
            print_char(c);
        }
        return;
    }
    if (why >> 26 == 0x15 && x[8] == 2) tasks[PROGRAM].state = ENDED;   // system call 2: exit
    else if (why >> 26 == 0x15) { x[0] = -1; return; }                  // there is no other call
    else {                                                              // anything else: the program is stopped
        u32 kind = why >> 26;                                           // 0x20, 0x24: an address it may not use. FAR says which
        tasks[PROGRAM].state = STOPPED; tasks[PROGRAM].why = kind;
        tasks[PROGRAM].where = kind == 0x20 || kind == 0x24 ? where : x[31];            // for other faults: where it was
    }
    x[31] = (u64)park; x[32] = 0x345;                   // eret goes not back into the program, but to park, in EL1
}

// ---- the commands. The card is read and written with interrupts held back

static int show(const struct entry *e, const char *_) {
    if (!is_file(e)) return 0;
    for (int i = 0; i < 11; i++) print_char(e->name[i]);
    print(" "); print_number(e->size); print("\n");
    return 0;                                           // go on with the next one
}
static void ls(char *_) { u64 was = irq_off(); look(show, 0); irq_back(was); }

enum { NO_FILE = -1, TOO_BIG = -2, BROKEN = -3 };
static int fetch(const char *name, void *to, u32 room) {                // the size of the file, or why not
    u64 was = irq_off();
    struct entry *e = find(name); int size = NO_FILE;
    if (e) size = e->size >= room ? TOO_BIG : file_read(e, to) ? (int)e->size : BROKEN;
    irq_back(was);
    return size;
}
static u8 text[MOST * 4096 + 512] BUFFER;               // a file is read in whole blocks
static const char *why_not(int size) { return size == NO_FILE ? "no such file\n" : size == TOO_BIG ? "bigger than 64 KB\n" : "broken chain\n"; }

static void cat(char *name) {
    int size = fetch(name, text, MOST * 4096 + 1);
    if (size < 0) { print(why_not(size)); return; }
    text[size] = 0;
    print((char *)text);
}
static void write(char *name) {                         // write note.txt hello
    static char line[512] BUFFER; char *from = name; u32 n = 0;
    while (*from && *from != ' ') from++;
    if (*from) *from++ = 0;
    if (!*name) { print("write NAME TEXT\n"); return; }
    while (*from) line[n++] = *from++;
    line[n++] = '\n';
    u64 was = irq_off(); int done = file_write(name, line, n); irq_back(was);
    print(done ? "written\n" : sd_bad ? "the card does not answer\n" : "the card is full\n");
}
static void run_program(char *name) {                   // run hello.bin
    int size = fetch(name, text, MOST * 4096 + 1);
    if (size <= 0) { print(size ? why_not(size) : "an empty file\n"); return; }
    struct task *t = &tasks[PROGRAM];
    u64 *space = space_for(text, size);
    u64 was = irq_off();                                // the timer must not see half a task
    create(t, PROGRAM_AT, 0x340, space); t->sp_el0 = STACK_TOP;
    irq_back(was);
    while (t->state == READY) __asm__ volatile("wfi");  // the shell waits, the clock goes on
    if (t->state == CUT) print("stopped: Ctrl-C\n");
    if (t->state == STOPPED) {
        int memory = t->why == 0x20 || t->why == 0x24;                  // the kernel lies below the programs
        print(memory && t->where < PROGRAM_AT ? "stopped: it touched the kernel, class " : "stopped: fault, class ");
        print_hex(t->why, 2); print(" at "); print_hex(t->where, 8); print("\n");
    }
    t->state = NONE;
    while (owns) page_free(owned[--owns]);              // its pages are free for the next one
}

static const struct command table[] = {
    { "help", help }, { "clear", clear_screen }, { "echo", echo },
    { "ls", ls },
    { "cat", cat },
    { "write", write },
    { "run", run_program },
    { 0 } };

// ---- the start

static void map_kernel(void) {                          // map_all of mmu.h, and two things more
    map_all();
    for (u32 i = 0; i < 512; i++) l2[i] |= 1UL << 54;   // EL0 takes no instructions from the kernel
    l1[1] |= 1UL << 54;
    for (u64 i = base >> 21; i <= (base + ask[24] - 1) >> 21; i++)     // the picture: every write has to reach the RAM,
        l2[i] = i << 21 | USED | VALID | DEVICE | XN;                  // where the screen is read from, not stay in a cache
}

void main(void) {
    u64 level, control;
    to_el1(); uart_on(); screen_on(); sd_on();
    int card = fat_on();
    map_kernel(); mmu_on();
    __asm__ volatile("msr cntkctl_el1, xzr");           // EL0 may not touch the timers
    __asm__ volatile("mrs %0, CurrentEL\n mrs %1, sctlr_el1" : "=r"(level), "=r"(control));
    print("OS v4\nEL"); print_number(level >> 2); print(", mmu "); print_number(control & 1); print(", cache "); print_number(control >> 2 & 1); print("\n");
    if (!card) print(sd_bad ? "no card, or it does not answer\n" : "no FAT32 card\n");
    tasks[SHELL].space = l1; tasks[SHELL].state = READY;                // main goes on as the first task
    create(&tasks[CLOCK], (u64)clock_task, 0x345, l1);
    timer_on(100); uart_irq_on(); irq_on();
    shell(table);
}
