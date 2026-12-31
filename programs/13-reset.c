// 13: restart, and factory reset. What is kept lies on the card, so a restart leaves it and a factory reset forgets it
#include "pi.h"
#include "fat.h"
#include "boot.h"
enum { NOTE = 1 };                                  // a block that belongs to no file: K = something is kept
static u8 note[512] BUFFER;

static void remember(char c) { note[0] = c; sd_write(NOTE, note); }

static void restart(void) {                         // the chip resets itself, and the firmware begins from the start
    while (REG(UART + 0x18) & 1 << 3) {}            // the last letter is still on its way
    REG(PM + 0x24) = 0x5A000000 | 10;               // the watchdog waits 10 of 65536 parts of a second
    REG(PM + 0x1C) = 0x5A000000 | 0x20;
    for (;;) {}
}
void main(void) {
    uart_on(); sd_on(); sd_read(NOTE, note);
    say(note[0] == 'K' ? "kept\n" : "nothing kept\n");
    for (;;) {
        say("k, r or f? ");
        while (REG(UART + 0x18) & 1 << 4) {}
        char c = REG(UART);
        if (c == 'k') { remember('K'); say("keep\n"); }
        else if (c == 'r') { say("restart\n"); restart(); }
        else if (c == 'f') {                        // forget first, read it back, and only then restart
            remember(0); note[0] = '?'; sd_read(NOTE, note);
            if (sd_bad || note[0]) { say("the card still has it\n"); continue; }
            say("factory reset\n"); restart();
        } else say("?\n");
    }
}
