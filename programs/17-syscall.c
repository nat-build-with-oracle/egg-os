// 17: a program in EL0 asks the kernel in EL1 to print; then it tries to read the kernel
#include "pi.h"
#include "mmu.h"
__asm__(
    ".balign 8\n"
    "user:\n"
    " adr x0, 1f\n"                                 // x0: what to print
    " mov x8, #1\n"                                 // x8: which system call
    " svc #0\n"
    " mov x1, #0x80000\n"                           // here lies the kernel
    " ldr w2, [x1]\n"
    " b .\n"
    "1: .asciz \"hello from EL0\\n\"\n"
    ".balign 8\n"
    "user_end:\n");
extern const u64 user[], user_end[];

void fault(u64 *x, u64 why, u64 where) {
    if (why >> 26 == 0x15 && x[8] == 1) {           // SVC, system call 1: print
        say((char *)x[0]);
        x[0] = 0;                                   // the answer
        return;                                     // eret: back to EL0
    }
    say("class "); hex(why >> 26, 2); say(" at "); hex(where, 8); say("\n");
    for (;;) __asm__("wfe");
}
void main(void) {
    volatile u64 *to = (u64 *)0x200000;
    to_el1(); uart_on();
    for (const u64 *p = user; p < user_end; p++) *to++ = *p;
    map_all();
    l2[1] |= USER;                                  // only 0x200000 to 0x3FFFFF is open to EL0
    mmu_on();
    __asm__ volatile(
        "msr sp_el0, %0\n"                          // its own stack
        "msr elr_el1, %1\n"                         // its first instruction
        "msr spsr_el1, %2\n"                        // EL0
        "eret" :: "r"(0x400000UL), "r"(0x200000UL), "r"(0x3C0UL));
}
