// 08: start the SD card, read block 0, write another block and read it back
#include "pi.h"
#include "sd.h"

void main(void) {
    static u8 b[512] BUFFER; int wrong = 0;
    uart_on();
    say("CMD8 "); hex(sd_on(), 3);
    if (sd_bad) { say(" no card, or it does not answer\n"); return; }
    sd_read(0, b);
    say(" end "); hex(b[510], 2); hex(b[511], 2); say(" type "); hex(b[450], 2);
    for (int i = 0; i < 512; i++) b[i] = i * 7;
    sd_write(9, b);                                 // between the partition table and the first partition nobody lives
    for (int i = 0; i < 512; i++) b[i] = 0;
    sd_read(9, b);
    for (int i = 0; i < 512; i++) wrong += b[i] != (u8)(i * 7);
    say(" block 9 wrong "); hex(wrong, 3); say("\n");
    if (sd_bad) say("the card gave an error, or stopped answering\n");
}
