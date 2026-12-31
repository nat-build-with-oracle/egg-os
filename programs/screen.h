// screen.h: a picture of 640 x 480 from the firmware, and letters of 8 x 8 pixels on it
#include "font.h"
enum { WIDTH = 640, HEIGHT = 480, COLUMNS = WIDTH / 8, ROWS = HEIGHT / 8, INK = 0xFFFFFF, GROUND = 0x10243C };

static volatile u32 ask[30] BUFFER = {
    sizeof ask, 0,
    0x48003, 8, 0, WIDTH, HEIGHT,                   // size of the screen
    0x48004, 8, 0, WIDTH, HEIGHT,                   // size of the buffer
    0x48005, 4, 0, 32,                              // bits for one pixel
    0x48006, 4, 0, 0,                               // order of the colours: 0xRRGGBB
    0x40001, 8, 0, 4096, 0,                         // [23] base, [24] size
    0x40008, 4, 0, 0,                               // [28] pitch: bytes in one row
    0 };
static u64 base, pitch; static u32 column, row;

static void box(u32 x, u32 y, u32 w, u32 h, u32 colour) {
    for (u32 j = y; j < y + h; j++)
        for (u32 i = x; i < x + w; i++)
            REG(base + j * pitch + i * 4) = colour;
}
static void clear(void) { box(0, 0, WIDTH, HEIGHT, GROUND); column = row = 0; }

static void screen_on(void) {
    u32 begin = micros(), answer = 0, mine = (u32)(u64)ask | 8;             // where the request lies, for channel 8
    while (REG(MAILBOX + 0x38) & 0x80000000 && micros() - begin < 1000000) {}           // the one we write to is full
    REG(MAILBOX + 0x20) = mine;
    while (answer != mine && micros() - begin < 1000000)                    // an answer for another channel is not ours
        if (!(REG(MAILBOX + 0x18) & 0x40000000)) answer = REG(MAILBOX);     // else: empty, no answer yet
    base = ask[23] & 0x3FFFFFFF;                    // the answer is a bus address
    pitch = ask[28];
    if (answer != mine || ask[1] != 0x80000000 || !ask[24] || !base || !pitch) {      // a picture has a size
        base = 0x10000000; pitch = WIDTH * 4;       // no picture: draw into RAM that nobody uses, not over the kernel
        if (REG(UART + 0x30) & 1) say("no picture from the firmware\n");
    }
    clear();
}

static void draw_char(char c, u32 column, u32 row) {
    const u8 *glyph = font[c - ' '];
    for (u32 y = 0; y < 8; y++)
        for (u32 x = 0; x < 8; x++)
            REG(base + (row * 8 + y) * pitch + (column * 8 + x) * 4) = glyph[y] >> x & 1 ? INK : GROUND;
}
static void scroll(void) {
    u64 end = base + (HEIGHT - 8) * pitch;
    for (u64 a = base; a < end; a += 4) REG(a) = REG(a + 8 * pitch);        // every row moves up by one
    box(0, HEIGHT - 8, WIDTH, 8, GROUND);                                   // the last one is empty
}
static void print_char(char c) {
    if (c == '\b' && !column && row) { row--; column = COLUMNS; }             // back over the edge: to the end of the row above
    if (c == '\b') { if (column) draw_char(' ', --column, row); return; }
    if (c == '\n' || column == COLUMNS) { column = 0; row++; }
    if (row == ROWS) { scroll(); row--; }
    if (c >= ' ' && c <= '~') draw_char(c, column++, row);
}
static void print(const char *s) { while (*s) print_char(*s++); }
static void print_number(u32 n) { if (n > 9) print_number(n / 10); print_char('0' + n % 10); }
