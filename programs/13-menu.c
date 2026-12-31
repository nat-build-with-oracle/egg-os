// 13: two kernels on the card. A is in use, B is on trial; when B hangs, the watchdog brings A back
#include "pi.h"
#include "fat.h"
#include "boot.h"
enum { NOTE = 1 };                                  // a block that belongs to no file: T = B is being tried, W = B works
static u8 note[512] BUFFER;

static void remember(char c) { note[0] = c; sd_write(NOTE, note); }

static char menu(char usual) {                      // a or b; who types nothing for 3 seconds gets the usual one
    say("a or b? ");
    for (u32 begin = micros(); micros() - begin < 3000000; )
        if (!(REG(UART + 0x18) & 1 << 4)) return REG(UART) | 32;
    return usual;
}
void main(void) {
    uart_on(); sd_on(); fat_on(); sd_read(NOTE, note);
    if (note[0] == 'T') { say("b did not come up, "); remember(0); }
    char c = menu(note[0] == 'W' ? 'b' : 'a');
    say(c == 'b' ? "b: " : "a: ");
    const char *wrong = load(c == 'b' ? "kernelb.img" : "kernela.img");
    if (wrong && c == 'b') { say(wrong); say(", a: "); wrong = load("kernela.img"); c = 'a'; }
    if (wrong) { say(wrong); return; }
    if (c == 'b') { if (note[0] != 'W') remember('T'); watchdog(5); }
    jump();
}
