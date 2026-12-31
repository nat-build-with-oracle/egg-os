// 03: a text goes out through the UART
.include "uart.inc"
.section .text.start
.global _start
_start:
    uart_init
    adr  x1, text
next:
    ldrb w2, [x1], #1
    cbz  w2, done
1:  ldr  w3, [x0, #0x18]            // FR
    tbnz w3, #5, 1b                 // TXFF = 1: the FIFO is full
    str  w2, [x0]                   // DR
    b    next
done:
    b    done
text:
    .asciz "Hello\n"
