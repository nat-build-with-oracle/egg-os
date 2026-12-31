// 12: a program at 0x80000 moves itself to 0x1000000, puts another kernel at 0x80000 and starts it
.macro copy                         // from x0 to x1, until x0 reaches x2
9:  ldr  x3, [x0], #8
    str  x3, [x1], #8
    cmp  x0, x2
    b.lo 9b
    dsb  sy
    ic   iallu                      // no old instructions from the cache
    dsb  sy
    isb
.endm
.section .text.start
.global _start
_start:
    adr  x0, _start
    mov  x1, #0x1000000
    adr  x2, end
    copy
    adr  x0, _start
    adr  x4, moved
    sub  x4, x4, x0
    mov  x1, #0x1000000
    add  x1, x1, x4
    br   x1
moved:                              // the same program, now in its new place
    adr  x0, kernel
    mov  x1, #0x80000
    adr  x2, end
    copy
    mov  x1, #0x80000
    br   x1
.balign 8
kernel:
    .incbin "03-uart.img"
.balign 8
end:
