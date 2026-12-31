// 14: the timer and the keyboard call the CPU; nobody asks them
#include "pi.h"
#include "irq.h"
static volatile u32 ticks;

u64 *irq(u64 *sp) {
    u32 who = REG(0x40000060);                      // core 0: bit 1 = its timer, bit 8 = a device
    if (who & 1 << 1) { timer_again(10); ticks++; }
    if (who & 1 << 8)
        while (!(REG(UART + 0x18) & 1 << 4))        // until the RX FIFO is empty
            put(REG(UART));
    return sp;                                      // go on where it was
}
void main(void) {
    u64 level;
    to_el1();
    uart_on();
    __asm__("mrs %0, CurrentEL" : "=r"(level));
    say("EL"); hex(level >> 2, 1); say("\n");
    timer_on(10); uart_irq_on(); irq_on();
    for (u32 seen = 0; ; ) {                        // the kernel's own work
        __asm__("wfi");                             // sleep until somebody calls
        if (ticks / 10 != seen) { seen = ticks / 10; say("."); }        // a second is over
    }
}
