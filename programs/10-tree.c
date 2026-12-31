// 10, more: directories and long names on the card: ls, cd, pwd, mkdir, rm, rmdir, cat, write, cp, mv
#include "pi.h"
#include "screen.h"
#include "line.h"                                   // key()
#include "shell.h"                                  // run()
#include "tree.h"

static u8 whole[65536] BUFFER;                      // cat and cp take a file as one piece, up to 64 KB

static void glyph(u8 c) {                           // the font has ASCII only: any other letter is one '?'
    if ((c & 0xC0) != 0x80) print_char(c >= 0x80 ? '?' : c == '\t' ? ' ' : c);     // 10xxxxxx: more of the same letter
}
static void show_byte(u8 c) { put(c); glyph(c); }   // what we answer goes to the serial line too, where Thai stays Thai
static void show(const char *s) { while (*s) show_byte(*s++); }
static void show_number(u32 n) { if (n > 9) show_number(n / 10); show_byte('0' + n % 10); }
static void answer(const char *wrong, const char *done) { show(sd_bad ? "not done" : wrong ? wrong : done); show("\n"); }

static char *word(char **rest) {                    // the next argument. "in quotes" if it has a space
    char *s = *rest, end = ' ';
    while (*s == ' ') s++;
    if (*s == '"') end = '"', s++;
    char *e = s;
    while (*e && *e != end) e++;
    if (*e) *e++ = 0;
    while (*e == ' ') e++;
    *rest = e;
    return s;
}
static char *whole_path(char *a) { return *a == '"' ? word(&a) : a; }         // one argument: spaces need no quotes

static void one(const struct item *it) {
    show(it->name);
    if (it->e.kind & 0x10) show("/\n");
    else { show("  "); show_number(it->e.size); show("\n"); }
}
static void ls(char *argument) {
    char *path = whole_path(argument);
    const char *wrong = resolve(path, &from);
    if (!wrong && from.found && !(from.it.e.kind & 0x10)) { one(&from.it); return; }
    if (!wrong) wrong = directory(path, &from);
    if (wrong) { answer(wrong, 0); return; }
    struct walk w;
    open_at(&w, here_(&from));
    while (read_item(&w, &from.it)) if (!is_dot(from.it.brief)) one(&from.it);
    if (w.c.broken) show("broken chain\n");
}
static void cd(char *argument) {
    char *path = whole_path(argument);
    const char *wrong = directory(*path ? path : "/", &to);
    if (wrong) answer(wrong, 0); else copy(cwd, to.full, PATH);
}
static void pwd(char *_) { show(*cwd ? cwd : "/"); show("\n"); }
static void cat(char *argument) {
    char *path = whole_path(argument);
    u32 size;
    const char *wrong = load(path, whole, sizeof whole, &size);
    if (wrong) { answer(wrong, 0); return; }
    for (u32 i = 0; i < size; i++) show_byte(whole[i]);
    if (column) show("\n");
}
static void mkdir(char *path) { answer(make_directory(whole_path(path)), "made"); }
static void rm(char *path) { answer(take_away(whole_path(path), 0), "removed"); }
static void rmdir(char *path) { answer(take_away(whole_path(path), 1), "removed"); }

static void write(char *argument) {                 // write PATH TEXT; no text: a file of 0 byte
    char *path = word(&argument);
    u32 n = length(argument);
    if (!*path) { show("write PATH TEXT\n"); return; }
    if (n) argument[n++] = '\n';                    // the line has room for it
    answer(save(path, (u8 *)argument, n), "written");
}
static void cp(char *argument) {
    char *old = word(&argument), *new_ = word(&argument);
    u32 size = 0;
    const char *wrong = load(old, whole, sizeof whole, &size);
    if (!wrong) wrong = save(new_, whole, size);
    answer(wrong, "copied");
}
static void mv(char *argument) {
    char *old = word(&argument), *new_ = word(&argument);
    if (!*new_) show("mv OLD NEW\n"); else answer(move(old, new_), "moved");
}

static void read_bytes(char *line, u32 room) {      // as read_line, but it also takes the bytes of UTF-8: a Thai name
    u32 n = 0;
    for (;;) {
        u8 c = key();
        if (c == '\r' || c == '\n') break;
        if (c == 127 || c == '\b') {                // one letter back, however many bytes it has
            if (n) { while (--n && (line[n] & 0xC0) == 0x80) {} print("\b"); }
        } else if (c >= ' ' && n < room - 2) { line[n++] = c; glyph(c); }
    }
    line[n] = 0; print("\n");
}
static const struct command table[] = {
    { "help", help }, { "clear", clear_screen }, { "ls", ls }, { "cd", cd }, { "pwd", pwd }, { "mkdir", mkdir },
    { "rm", rm }, { "rmdir", rmdir }, { "cat", cat }, { "write", write }, { "cp", cp }, { "mv", mv },
    { 0 } };

void main(void) {
    static char line[PATH];                         // a name of 255 letters is longer than a row of the screen
    uart_on(); screen_on(); sd_on();
    print("tree\n");
    if (!fat_on()) show(sd_bad ? "no card, or it does not answer\n" : "no FAT32 card\n");
    else if (doubt()) show("this card was not put away properly: let a computer check it (fsck). Until then rm gives back no room\n");
    commands = table;
    for (;;) {
        show("> "); read_bytes(line, sizeof line); run(line);
        if (sd_bad) show("the card does not answer: nothing is written any more\n");
    }
}
