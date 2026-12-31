// fat.h: files in the root directory of a FAT32 card. A name has 8 letters and 3
#include "sd.h"
struct entry { char name[11]; u8 kind, other[8]; u16 high, time, date, low; u32 size; };        // 32 byte. high and low: its first cluster
static struct { u32 first, fat, fats, length, data, per, root, last; } disk;                    // blocks; root and last are clusters
static u8 shelf[512] BUFFER; static u32 at;         // a block of the directory, and which one
static u32 part[128] BUFFER, held;                  // a block of the FAT, and which one

static u32 two(const u8 *p) { return p[0] | p[1] << 8; }
static u32 four(const u8 *p) { return two(p) | two(p + 2) << 16; }

static int fat_on(void) {
    sd_read(0, shelf);                              // MBR
    disk.first = four(shelf + 446 + 8);             // partition 1 begins here
    if (two(shelf + 510) != 0xAA55 || !disk.first) return 0;
    sd_read(disk.first, shelf);                     // its boot sector
    disk.per = shelf[13];                           // blocks in a cluster
    disk.fat = disk.first + two(shelf + 14);        // the FAT begins here
    disk.fats = shelf[16];                          // how many copies of it
    disk.length = four(shelf + 36);                 // blocks in one copy
    disk.data = disk.fat + disk.fats * disk.length; // cluster 2
    disk.root = four(shelf + 44);                   // the root directory
    if (!disk.per || !disk.length) return 0;        // not FAT32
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
static int is_end(u32 cluster) { return cluster < 2 || cluster >= 0x0FFFFFF8; }

static int is_file(const struct entry *e) { return e->name[0] && (u8)e->name[0] != 0xE5 && !(e->kind & 0x1A); }     // not empty, deleted, hidden, a label, a directory
static struct entry *look(int (*wanted)(const struct entry *, const char *), const char *name) {     // the first entry of the root directory that is wanted
    for (u32 c = disk.root; !is_end(c); c = next(c))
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

static void file_read(const struct entry *e, void *to) {                // whole blocks: up to 511 byte more than the file has
    u32 left = e->size;
    for (u32 c = e->high << 16 | e->low; left && !is_end(c); c = next(c))
        for (u32 k = 0; k < disk.per && left; k++) {
            sd_read(place(c) + k, to);
            to += 512; left -= left < 512 ? left : 512;
        }
}

static void join(u32 cluster, u32 to) {             // the next cluster of this one, in every copy of the FAT
    *link(cluster) = to;
    for (u32 k = 0; k < disk.fats; k++) sd_write(held + k * disk.length, part);
}
static int file_write(const char *name, const void *from, u32 size) {
    u32 first = 0, now = 0, left = size, c = 1, old = 0;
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
    while (!is_end(old)) { c = next(old); join(old, 0); old = c; }      // 3: what it had before is free again
    sd_read(disk.first + 1, shelf);                 // the count of free clusters: nobody knows it now
    for (int i = 488; i < 496; i++) shelf[i] = 0xFF;
    sd_write(disk.first + 1, shelf);
    return 1;
}
