// main.c: sd-model IMAGE JOURNAL name=value... fault=silent@17#3x2... -- actions
// actions: o (sd_on), m (fat_on), r:BLOCK:FILE, w:BLOCK:FILE, G/g:NAME:FILE (read), P/p:NAME:FILE (write), d:NAME, x:NAME, X:NAME, v:OLD:NEW. Capitals G, P: fat.h
// For each action one line: "did ACTION | what the user hears | virtual ms | commands | writes"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include "model.h"
const char *act(char, const char *, const char *, unsigned char *, unsigned *, unsigned);
int card_is_bad(void);

int main(int n, char **v) {
    static unsigned char text[1 << 22] __attribute__((aligned(16)));
    struct { const char *name; int *to; } options[] = { { "kind", &m.kind }, { "stick", &m.stick }, { "crc_ready", &m.crc_ready }, { "strict_off", &m.strict_off }, { "cold", &m.cold },
        { "reset_us", &m.reset_us }, { "init_ms", &m.init_ms }, { "busy_us", &m.busy_us }, { "access_us", &m.access_us }, { "patience", &m.patience }, { "limit", &m.limit } };
    setvbuf(stdout, 0, _IOLBF, 0);
    if (n < 4) return 9;
    int f = open(v[1], O_RDONLY), i = 3; struct stat s;
    if (f < 0 || fstat(f, &s)) { perror(v[1]); return 9; }
    m.blocks = s.st_size / 512; m.image = mmap(0, s.st_size, PROT_READ | PROT_WRITE, MAP_PRIVATE, f, 0);        // the file itself stays as it is; the journal says what was written
    for (; i < n && strcmp(v[i], "--"); i++) {
        struct fault *w = &m.fault[m.faults]; char *is = strchr(v[i], '='); int found = 0; w->from = 1; w->times = 1 << 30;
        if (!strncmp(v[i], "fault=", 6)) { if (m.faults == 8 || sscanf(v[i] + 6, "%11[a-z]@%d#%dx%d", w->kind, &w->index, &w->from, &w->times) < 2) return 9; m.faults++; continue; }
        if (!strncmp(v[i], "base=", 5)) { m.base = atof(v[i] + 5); continue; }
        for (unsigned k = 0; is && k < sizeof options / sizeof *options; k++) if (!strncmp(v[i], options[k].name, is - v[i]) && !options[k].name[is - v[i]]) *options[k].to = atoi(is + 1), found = 1;
        if (!found) { fprintf(stderr, "no option %s\n", v[i]); return 9; }
    }
    model_start(v[2]);
    for (i++; i < n; i++) {
        char what = v[i][0], *a = strchr(v[i], ':'), *b = 0; unsigned size = 0;
        if (a) { *a++ = 0; if ((b = strrchr(a, ':'))) *b++ = 0; }
        memset(text, 0xEE, sizeof text);
        if (strchr("wPp", what)) { FILE *in = fopen(b, "rb"); if (!in) return 9; size = fread(text, 1, sizeof text, in); fclose(in); }
        if (strchr("rw", what)) size = atoi(a);
        m.begun = model_time(); model_rest();
        unsigned c = m.commands, w = m.writes; const char *said = "HANG";
        if (!setjmp(stopped)) { said = act(what, a, b, text, &size, sizeof text - 512); model_rest(); }
        if (what == 'o' && !said) printf("cmd8 %x\n", size);
        if (strchr("rGg", what) && !said) { FILE *out = fopen(b, "wb"); fwrite(text, 1, size, out); fclose(out); }
        printf("did %c %s | %s%s | %llu | %u | %u\n", what, a ? a : "", said ? said : "done", card_is_bad() ? ", card is bad" : "", (model_time() - m.begun) / 1000000, m.commands - c, m.writes - w);
        if (m.hung) return 3;
    }
    printf("seen 17 %d\nseen 24 %d\n", model_seen(17), model_seen(24));
    return 0;
}
