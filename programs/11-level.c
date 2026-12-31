// 11: how does a kernel begin? The exception level, the address of its first instruction, an empty .bss
#include "pi.h"
u32 nothing;                                        // no value given, so it lies in .bss

void main(void) {
    u64 level, first;
    __asm__("mrs %0, CurrentEL" : "=r"(level));
    __asm__("adr %0, _start" : "=r"(first));
    uart_on();
    say("EL"); hex(level >> 2, 1);
    say(" _start "); hex(first, 8);
    say(" bss "); hex(nothing, 8); say("\n");
}
