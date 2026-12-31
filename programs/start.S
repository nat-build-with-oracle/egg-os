// start.S: the first instructions of every kernel here that goes on in C
.section .text.start
.global _start
_start:
    mrs  x0, mpidr_el1              // which core is this?
    and  x0, x0, #3
    cbnz x0, wait                   // 1, 2 and 3 wait
#ifdef HOME                         // a bootloader moves away first: the next kernel needs this place
    adr  x0, _start                 // from here
    ldr  x1, =_start                // to HOME, for which it was linked
    ldr  x2, =image_end
1:  ldp  x3, x4, [x0], #16
    stp  x3, x4, [x1], #16
    cmp  x1, x2
    b.lo 1b
    dsb  sy
    ic   iallu                      // no old instructions from the cache
    dsb  sy
    isb
    ldr  x0, =moved
    br   x0
moved:
#endif
    ldr  x0, =_start
    mov  sp, x0                     // the stack grows down from here
    ldr  x0, =bss_start
    ldr  x1, =bss_end
zero:
    cmp  x0, x1
    b.hs ready
    str  xzr, [x0], #8              // .bss: the variables that begin as 0
    b    zero
ready:
    bl   main
wait:
    wfe
    b    wait
