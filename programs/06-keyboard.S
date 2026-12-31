// 06: a key comes in through the UART and goes back out
.include "uart.inc"
.section .text.start
.global _start
_start:
    uart_init
key:
    ldr  w1, [x0, #0x18]            // FR
    tbnz w1, #4, key                // RXFE = 1: nothing there yet
    ldr  w2, [x0]                   // DR: the key
1:  ldr  w1, [x0, #0x18]
    tbnz w1, #5, 1b                 // TXFF = 1: full
    str  w2, [x0]
    b    key
