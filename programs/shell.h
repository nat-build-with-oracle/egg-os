// shell.h: take a command, do it, show it, wait for the next one
struct command { const char *name; void (*run)(char *argument); };
static const struct command *commands;              // the last one has no name

static int same(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }

static void run(char *line) {
    char *argument = line;
    while (*argument && *argument != ' ') argument++;
    if (*argument) *argument++ = 0;                 // "echo hi" becomes "echo" and "hi"
    for (const struct command *c = commands; c->name; c++)
        if (same(line, c->name)) { c->run(argument); return; }
    if (*line) { print(line); print("? try help\n"); }
}
static void shell(const struct command *known) {
    static char line[COLUMNS];
    commands = known;
    for (;;) { print("> "); read_line(line, sizeof line); run(line); }
}

static void help(char *_) { for (const struct command *c = commands; c->name; c++) { print(c->name); print(c[1].name ? ", " : "\n"); } }
static void clear_screen(char *_) { clear(); }
static void echo(char *text) { print(text); print("\n"); }
