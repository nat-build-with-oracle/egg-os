// 02: GPIO 29 is the ACT LED of a Raspberry Pi 3 A+. Output, on, look at the pin, wait, off, wait, again
.section .text.start
.global _start
_start:
    ldr  x0, =0x3F200000            // GPIO registers
    ldr  w1, [x0, #0x08]            // GPFSEL2: pins 20 to 29, three bits each
    bic  w1, w1, #(7 << 27)
    orr  w1, w1, #(1 << 27)         // pin 29 = 001 = output
    str  w1, [x0, #0x08]
    mov  w2, #(1 << 29)
again:
    str  w2, [x0, #0x1C]            // GPSET0: 3.3 V
high:
    ldr  w3, [x0, #0x34]            // GPLEV0: the level at the pin itself
    tbz  w3, #29, high              // until it is 1
    bl   delay
    str  w2, [x0, #0x28]            // GPCLR0: 0 V
    bl   delay
    b    again
delay:
    mov  x3, #0x4000000
1:  subs x3, x3, #1
    b.ne 1b
    ret
