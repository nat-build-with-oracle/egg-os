// UART0 (PL011) on GPIO 14 and 15, 115200 baud from a clock of 48 MHz. Leaves its address in x0
.macro uart_init
    ldr  x0, =0x3F200000
    ldr  w1, [x0, #0x04]            // GPFSEL1: pins 10 to 19
    bic  w1, w1, #(0x3F << 12)
    orr  w1, w1, #(4 << 12)         // pin 14 = 100 = ALT0: TX
    orr  w1, w1, #(4 << 15)         // pin 15 = 100 = ALT0: RX
    str  w1, [x0, #0x04]
    ldr  w1, [x0, #0x0C]            // GPFSEL3: pins 30 to 39
    bic  w1, w1, #(0x3F << 6)       // 32 and 33 = 000 = input: on the board Bluetooth would share this UART
    str  w1, [x0, #0x0C]
    mov  w1, #2                     // pin 15 (RX) is pulled up: with no cable it would read as a stream of zeros
    str  w1, [x0, #0x94]            // GPPUD: up
    mov  w1, #150
7:  subs w1, w1, #1                 // the manual asks for 150 cycles
    b.ne 7b
    mov  w1, #(1 << 15)
    str  w1, [x0, #0x98]            // GPPUDCLK0: give it to pin 15
    mov  w1, #150
8:  subs w1, w1, #1
    b.ne 8b
    str  wzr, [x0, #0x94]
    str  wzr, [x0, #0x98]
    ldr  x0, =0x3F201000
    str  wzr, [x0, #0x30]           // CR: off while it is set
    mov  w1, #26
    str  w1, [x0, #0x24]            // IBRD: 48000000 / (16 * 115200) = 26.04
    mov  w1, #3
    str  w1, [x0, #0x28]            // FBRD
    mov  w1, #0x70
    str  w1, [x0, #0x2C]            // LCRH: 8 bits, FIFO on
    mov  w1, #0x301
    str  w1, [x0, #0x30]            // CR: on, send, receive
.endm
