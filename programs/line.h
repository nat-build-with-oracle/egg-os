// line.h: a line from the keyboard, letter by letter. It comes through the UART and is shown on the screen
static char key(void) {
    while (REG(UART + 0x18) & 1 << 4) {}            // FR, RXFE = 1: nothing there yet
    return REG(UART);
}
static void read_line(char *line, u32 room) {
    u32 n = 0;
    for (;;) {
        char c = key();
        if (c == '\r' || c == '\n') break;                                  // Enter
        if (c == 127 || c == '\b') { if (n) { n--; print("\b"); } }         // backspace
        else if (c >= ' ' && c <= '~' && n < room - 1) { line[n++] = c; print_char(c); }
    }
    line[n] = 0; print("\n");
}
