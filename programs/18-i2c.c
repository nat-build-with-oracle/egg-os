// 18: read a TMP105, a temperature sensor, at address 0x48 of I2C bus 1
#include "pi.h"
enum { CONTROL = I2C, STATUS = I2C + 4, LENGTH = I2C + 8, ADDRESS = I2C + 0xC, FIFO = I2C + 0x10 };

static void start(u32 bytes, u32 read) {
    REG(STATUS) = 0x302;                            // forget what was before
    REG(LENGTH) = bytes;
    REG(CONTROL) = 0x8080 | read;                   // on, START; read = 1: from the sensor to us
}
static void wait(u32 bit) { while (!(REG(STATUS) & (bit | 0x300))) {} }     // or an error: nobody answers

static u32 temperature(void) {
    u32 value = 0;
    start(1, 0); REG(FIFO) = 0; wait(2);            // write one byte: I want register 0. Until DONE
    start(2, 1);                                    // read two bytes
    for (int i = 0; i < 2; i++) { wait(0x20); value = value << 8 | REG(FIFO); }
    return value;
}
void main(void) {
    uart_on();
    GPFSEL(0) = (GPFSEL(0) & ~(0x3F << 6)) | 4 << 6 | 4 << 9;       // pins 2 and 3 = ALT0 = SDA, SCL
    REG(ADDRESS) = 0x48;
    for (;;) {
        u32 value = temperature();
        say(REG(STATUS) & 0x300 ? "error " : "read "); hex(value, 4); say("\n");
        if (REG(STATUS) & 0x300) REG(CONTROL) = 0x8030;             // both FIFOs empty: a byte that nobody took must not go out next time
        rest(300000);
    }
}
