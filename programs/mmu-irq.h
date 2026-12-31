// mmu-irq.h: mmu.h and irq.h in one kernel. Each of the two brings vectors.inc, and the assembler takes it only once
#include "mmu.h"                        // the table of vectors comes with this one
#define __asm__(lines)                  // so irq.h's line outside all functions is left out. "__asm__ volatile(...)" stays: a word stands before the bracket
#include "irq.h"
#undef __asm__
__attribute__((weak)) unsigned long *irq(unsigned long *sp);    // mmu.h has called irq weak; the one the program writes must say the same
