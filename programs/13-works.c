// a kernel that comes up: it stops the watchdog and says so on the card. For the test of 13
#include "pi.h"
#include "fat.h"
#include "boot.h"

void main(void) {
    static u8 note[512] BUFFER;
    uart_on(); sd_on();
    watchdog_off();
    note[0] = 'W'; sd_write(1, note);
    say("this is b, it works\n");
}
