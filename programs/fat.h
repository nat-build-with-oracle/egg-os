// fat.h: files in the root directory of a FAT32 card. A name has 8 letters and 3
#include "sd.h"
struct entry { char name[11]; u8 kind, other[8]; u16 high, time, date, low; u32 size; };        // 32 byte. high and low: its first cluster
static struct { u32 first, fat, fats, length, data, per, root, last, info; } disk;              // blocks; root and last are clusters
static u8 shelf[512] BUFFER; static u32 at;         // a block of the directory, and which one
static u32 part[128] BUFFER, held;                  // a block of the FAT, and which one

static u32 two(const u8 *p) { return p[0] | p[1] << 8; }
static u32 four(const u8 *p) { return two(p) | two(p + 2) << 16; }

static int fat_on(void) {
    sd_read(at = 0, shelf);                         // MBR
    disk.first = four(shelf + 446 + 8);             // partition 1 begins here
    if (two(shelf + 510) != 0xAA55 || !disk.first) return 0;
    sd_read(at = disk.first, shelf);                // its boot sector
    disk.per = shelf[13];                           // blocks in a cluster
    disk.fat = disk.first + two(shelf + 14);        // the FAT begins here
    disk.fats = shelf[16];                          // how many copies of it
    disk.length = four(shelf + 36);                 // blocks in one copy
    disk.data = disk.fat + disk.fats * disk.length; // cluster 2
    disk.root = four(shelf + 44);                   // the root directory
    disk.info = two(shelf + 48);                    // FSInfo, the block with the count of free clusters. 0 or 0xFFFF: there is none
    disk.info = disk.info && disk.info != 0xFFFF ? disk.first + disk.info : 0;
    if (!disk.per || !disk.length || two(shelf + 22)) return 0;        // not FAT32
    disk.last = 1 + (four(shelf + 32) - (disk.data - disk.first)) / disk.per;
    return 1;
}

static u32 place(u32 cluster) { return disk.data + (cluster - 2) * disk.per; }
static u32 *link(u32 cluster) {                     // its entry in the FAT, 4 byte
    u32 block = disk.fat + cluster / 128;
    if (block != held) sd_read(held = block, part);
    return &part[cluster % 128];
}
static u32 next(u32 cluster) { return *link(cluster) & 0x0FFFFFFF; }
static int is_end(u32 cluster) { return cluster < 2 || cluster > disk.last; }       // 0x0FFFFFF8 and up, or a number that is no cluster of this card
// The next one of the chain that begins at first; 0: the end, or the chain goes in a circle. "mark" is a cluster seen before:
// it moves on after 1, 2, 4, 8 ... steps, so a circle of any length comes back to it
static u32 onward(u32 first, u32 cluster) {
    static u32 mark, steps, span;
    if (cluster == first) mark = first, steps = 0, span = 1;
    u32 n = next(cluster);
    if (is_end(n) || n == mark || n == first) return 0;
    if (++steps == span) mark = n, span *= 2, steps = 0;
    return n;
}

static int is_file(const struct entry *e) { return e->name[0] && (u8)e->name[0] != 0xE5 && !(e->kind & 0x1A); }     // not empty, deleted, hidden, a label, a directory
static struct entry *look(int (*wanted)(const struct entry *, const char *), const char *name) {     // the first entry of the root directory that is wanted
    for (u32 c = disk.root; !is_end(c); c = onward(disk.root, c))
        for (u32 k = 0; k < disk.per; k++) {
            sd_read(at = place(c) + k, shelf);
            for (u32 i = 0; i < 512; i += sizeof(struct entry))
                if (wanted((struct entry *)(shelf + i), name)) return (struct entry *)(shelf + i);
        }
    return 0;
}

static void eight_three(const char *s, char *to) {  // "note.txt" is "NOTE    TXT"
    for (int i = 0; i < 11; i++) to[i] = ' ';
    for (int i = 0; *s && i < 11; s++)
        if (*s == '.') i = 8;
        else to[i++] = *s >= 'a' && *s <= 'z' ? *s - 32 : *s;
}
static int named(const struct entry *e, const char *name) {
    for (int i = 0; i < 11; i++) if (e->name[i] != name[i]) return 0;
    return is_file(e);
}
static int is_free(const struct entry *e, const char *_) { return !e->name[0] || (u8)e->name[0] == 0xE5; }
static struct entry *find(const char *name) { static char n[11]; eight_three(name, n); return look(named, n); }

static int file_read(const struct entry *e, void *to) {                 // whole blocks: up to 511 byte more than the file has. 0: its chain is broken
    u32 left = e->size, begin = e->high << 16 | e->low;
    for (u32 c = begin; left && !is_end(c); c = onward(begin, c))
        for (u32 k = 0; k < disk.per && left; k++) {
            sd_read(place(c) + k, to);
            to += 512; left -= left < 512 ? left : 512;
        }
    return !left && !sd_bad;
}

static void join(u32 cluster, u32 to) {             // the next cluster of this one, in every copy of the FAT
    u32 *e = link(cluster);
    *e = (*e & 0xF0000000) | to;                    // the top 4 bits are not ours
    for (u32 k = 0; k < disk.fats; k++) sd_write(held + k * disk.length, part);
}
static void set_free(u32 c) { while (!is_end(c)) { u32 n = next(c); join(c, 0); c = n; } }          // a whole chain. A circle ends at a cluster that is 0 by now
enum { PROPERLY = 0x08000000 };                     // bit 27 of entry 1: the card was put away properly. If not, two names may share a chain (tree.h)
static u32 first;                                   // of the text that is being written
static int put_file(const char *name, const void *from, u32 size) {
    u32 now = 0, left = size, c = 1, old = 0;
    while (left) {                                  // 1: the text, into free clusters
        do if (++c > disk.last) return 0; while (next(c));
        join(c, 0x0FFFFFFF);                        // so far the last one of this file
        if (now) join(now, c); else first = c;
        now = c;
        for (u32 k = 0; k < disk.per && left; k++) {
            sd_write(place(c) + k, from);
            from += 512; left -= left < 512 ? left : 512;
        }
    }
    struct entry *e = find(name);
    if (e) old = e->high << 16 | e->low;
    else {
        if (!(e = look(is_free, 0))) return 0;
        for (u32 i = 0; i < sizeof *e; i++) ((u8 *)e)[i] = 0;
        eight_three(name, e->name);
    }
    e->kind = 0x20; e->date = 0x5E21;               // 1 January 2027: this board has no clock
    e->high = first >> 16; e->low = first; e->size = size;
    sd_write(at, shelf);                            // 2: the entry, at the end. From here on the new text counts
    if (next(1) & PROPERLY) set_free(old);          // 3: what it had before is free again
    if (disk.info) sd_read(at = disk.info, shelf);  // the count of free clusters: nobody knows it now
    if (disk.info && four(shelf) == 0x41615252) {   // it is really that block
        for (int i = 488; i < 496; i++) shelf[i] = 0xFF;
        sd_write(disk.info, shelf);
    }
    return 1;
}
static int file_write(const char *name, const void *from, u32 size) {       // 0: no room on the card or in the directory, or sd_bad
    first = 0;
    if (put_file(name, from, size)) return !sd_bad;
    set_free(first);                                // the clusters it had taken so far
    return 0;
}
