// irq.h: interrupts for core 0: the table, the timer that every core has, the UART
__asm__(".include \"vectors.inc\"\n.weak fault");            // no fault() here: a fault would not be noticed
extern char vectors[];

static void timer_again(u32 per_second) {               // the next interrupt after a part of a second
    u64 f; __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(f));
    __asm__ volatile("msr cntp_tval_el0, %0" :: "r"(f / per_second));
}
static void timer_on(u32 per_second) {
    REG(0x40000040) = 1 << 1;                           // the timer of EL1 may interrupt core 0
    timer_again(per_second);
    __asm__ volatile("msr cntp_ctl_el0, %0" :: "r"(1UL));
}
static void uart_irq_on(void) {
    REG(UART + 0x38) = 1 << 4 | 1 << 6;                 // IMSC: letters in the RX FIFO, also a single one
    REG(0x3F00B214) = 1 << 25;                          // interrupt 57 is the UART: let it through
}
static void irq_on(void) {
    __asm__ volatile("msr vbar_el1, %0\n isb\n msr daifclr, #2" :: "r"(vectors));
}
