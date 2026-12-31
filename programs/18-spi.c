// 18, the other bus: ask a flash memory on SPI who it is
#include "pi.h"
enum { CS = SPI, FIFO = SPI + 4, CLK = SPI + 8 };

static u8 exchange(u8 out) {                        // 8 clocks: 8 bits go out while 8 others come in
    REG(FIFO) = out;
    while (!(REG(CS) & 1 << 16)) {}                 // DONE
    return REG(FIFO);
}
void main(void) {
    u32 id = 0;
    uart_on();
    GPFSEL(0) = (GPFSEL(0) & ~(7 << 24 | 7 << 27)) | 4 << 24 | 4 << 27;     // pins 8 and 9 = ALT0 = CE0, MISO
    GPFSEL(1) = (GPFSEL(1) & ~0x3F) | 4 | 4 << 3;                           // pins 10 and 11 = ALT0 = MOSI, SCLK
    REG(CLK) = 256;                                 // 1 to 2 MHz. Mode 0: SCLK rests at 0  
    REG(CS) = 1 << 7 | 3 << 4;                      // TA = 1: chip select goes to 0; both FIFOs empty
    exchange(0x9F);                                 // JEDEC ID
    for (int i = 0; i < 3; i++) id = id << 8 | exchange(0);
    REG(CS) = 0;                                    // chip select back to 1
    say("id "); hex(id, 6); say("\n");
}
