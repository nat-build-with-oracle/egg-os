// 09: the files on a card that a Mac has made; one of them is longer than a cluster
#include "pi.h"
#include "fat.h"

static int show(const struct entry *e, const char *_) {
    if (!is_file(e)) return 0;
    for (int i = 0; i < 11; i++) put(e->name[i]);
    say(" cluster "); hex(e->high << 16 | e->low, 4); say(" size "); hex(e->size, 6); say("\n");
    return 0;                                       // go on with the next one
}
void main(void) {
    static u8 text[1 << 16] BUFFER; u32 sum = 0;
    uart_on(); sd_on();
    if (!fat_on()) { say(sd_bad ? "no card, or it does not answer\n" : "no FAT32\n"); return; }
    say("cluster "); hex(disk.per * 512, 5); say(" byte\n");
    look(show, 0);
    struct entry *e = find("long.txt");
    if (!e) { say("no long.txt\n"); return; }
    if (e->size > sizeof text) { say("too big\n"); return; }
    u32 first_ = e->high << 16 | e->low;
    for (u32 c = first_; !is_end(c); c = onward(first_, c)) { hex(c, 4); say(" > "); }        // a chain in a circle ends, too
    if (!file_read(e, text)) { say("broken chain\n"); return; }
    for (u32 i = 0; i < e->size; i++) sum += text[i];
    say("end, sum "); hex(sum, 8); say("\n");
}
