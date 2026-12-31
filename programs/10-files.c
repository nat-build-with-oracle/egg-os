// 10: OS v2. The shell, and commands that keep something after the power is off
#include "pi.h"
#include "screen.h"
#include "line.h"
#include "shell.h"
#include "fat.h"

static int show(const struct entry *e, const char *_) {
    if (!is_file(e)) return 0;
    for (int i = 0; i < 11; i++) print_char(e->name[i]);
    print(" "); print_number(e->size); print("\n");
    return 0;                                       // go on with the next one
}
static void ls(char *_) { look(show, 0); }

static void cat(char *name) {
    static char text[1 << 16] BUFFER;
    struct entry *e = find(name);
    if (!e) { print("no such file\n"); return; }
    if (e->size >= sizeof text) { print("too big\n"); return; }
    int whole = file_read(e, text);
    text[e->size] = 0;
    print(text);
    if (!whole) print("broken chain\n");
}
static void write(char *name) {                     // write note.txt hello
    static char text[512] BUFFER; char *from = name; u32 n = 0;
    while (*from && *from != ' ') from++;
    if (*from) *from++ = 0;
    while (*from) text[n++] = *from++;
    text[n++] = '\n';
    print(file_write(name, text, n) ? "written\n" : sd_bad ? "the card does not answer\n" : "the card is full\n");
}

static const struct command table[] = {
    { "help", help }, { "clear", clear_screen }, { "echo", echo },
    { "ls", ls },
    { "cat", cat },
    { "write", write },
    { 0 } };

void main(void) {
    uart_on(); screen_on(); sd_on();
    print("OS v2\n");
    if (!fat_on()) print(sd_bad ? "no card, or it does not answer\n" : "no FAT32 card\n");
    shell(table);
}
