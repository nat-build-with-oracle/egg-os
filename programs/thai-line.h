// thai-line.h: a line from the keyboard, in code points. Backspace takes away the last one: one mark or one letter
enum { LINE = 200 };
static u32 typed[LINE], length;
static u32 start_column, start_row;                     // where the line began on the screen

static void add(u32 c) {
    if (length == LINE || c < ' ' || (c >= 0x200B && c <= 0x200D) || c == 0xFEFF) return;    // what can not be seen is not kept
    typed[length++] = c; thai_put(c);
}
static void redraw(void) {                              // erase the line and print it again: marks and rows come out right
    u32 y = start_row - scrolled;
    box(start_column * CELL_W, y * CELL_H, WIDTH - start_column * CELL_W, CELL_H, GROUND);
    if (row > y) box(0, (y + 1) * CELL_H, WIDTH, (row - y) * CELL_H, GROUND);
    column = start_column; row = y; forget();
    for (u32 i = 0; i < length; i++) thai_put(typed[i]);
}
static char key(void) {
    while (REG(UART + 0x18) & 1 << 4) {}                // FR, RXFE = 1: nothing there yet
    return REG(UART);
}
static void read_line(void) {                           // the line is in typed[0 .. length-1] afterwards
    struct utf8 u = { 0 };
    length = 0; start_column = column; start_row = row + scrolled; forget();
    for (;;) {
        u8 c = key();
        if (c == '\r' || c == '\n') break;
        if (c == 127 || c == '\b') { utf8_end(&u, add); if (length) { length--; redraw(); } }
        else utf8_byte(&u, c, add);
    }
    utf8_end(&u, add); thai_put('\n');
}
