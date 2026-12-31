// 15: two tasks that never give way; the timer stops one and lets the other go on
#include "pi.h"
#include "irq.h"
struct task { u64 *sp; u64 stack[512] BUFFER; };    // its registers lie on its stack while it waits
static struct task tasks[2]; static int now;

static void create(struct task *t, void (*first)(void)) {
    u64 *sp = t->stack + 512 - 34;                  // as if it had been stopped before its first instruction
    sp[31] = (u64)first;                            // ELR: where it goes on
    sp[32] = 0x345;                                 // SPSR: EL1, interrupts welcome
    t->sp = sp;
}
u64 *irq(u64 *sp) {
    timer_again(100);
    tasks[now].sp = sp;                             // the one that was stopped
    now = (now + 1) % 2;                            // round-robin
    return tasks[now].sp;                           // the one that goes on
}
static void a(void) { for (;;) { put('A'); rest(2000); } }
static void b(void) { for (;;) { put('B'); rest(2000); } }

void main(void) {
    to_el1();
    uart_on();
    create(&tasks[1], b);
    timer_on(100); irq_on();
    a();                                            // main goes on as the first task
}
