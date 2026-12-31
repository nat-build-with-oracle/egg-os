// tree.h: directories inside directories, long names, deleting. It stands on fat.h: the card, its FAT, one block of a directory
#include "fat.h"
enum { NAME = 260 * 3 + 1,                          // bytes of a name in UTF-8: 20 long entries hold 260 letters of 16 bit
       PATH = 1024, DEEP = 32, SLOTS = 21,          // a name takes at most 20 long entries and the short one
       ENTRIES = 65536 };                           // FAT32 allows no directory with more
#define DATE 0x5E21                                 // 1 January 2027: this board has no clock

static void copy(void *to, const void *from, u32 n) { for (u32 i = 0; i < n; i++) ((u8 *)to)[i] = ((const u8 *)from)[i]; }
static void fill(void *to, u8 with, u32 n) { for (u32 i = 0; i < n; i++) ((u8 *)to)[i] = with; }
static u32 length(const char *s) { u32 n = 0; while (s[n]) n++; return n; }
static u32 capital(u8 c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
static int alike(const char *a, const char *b) { while (*a && capital(*a) == capital(*b)) a++, b++; return *a == *b; }    // FAT does not tell "A" from "a"
static int is_dot(const char *s) { return s[0] == '.' && (!s[1] || (s[1] == '.' && !s[2])); }
static u32 cluster_of(const struct entry *e) { return (u32)e->high << 16 | e->low; }

// ---- blocks and the FAT

static u8 *block(u32 n) { if (n != at) sd_read(at = n, shelf); return shelf; }      // shelf holds block "at"
static void keep(void) { sd_write(at, shelf); }
static void put_block(u32 n, const void *from) {    // a block that does not go through shelf: shelf must not show the old one
    if (n == at) at = 0;
    sd_write(n, from);
}
static int good(u32 c) { return c >= 2 && c <= disk.last; }

static void set(u32 cluster, u32 to) {              // its entry, in every copy of the FAT
    static int told;
    if (!told) {                                    // first of all: nobody knows any more how many clusters are free
        u8 *info = block(disk.info);                // 0: there is none, and block 0 does not begin so
        if (four(info) == 0x41615252) { fill(info + 488, 0xFF, 8); keep(); }
        told = 1;
    }
    u32 *e = link(cluster);
    *e = (*e & 0xF0000000) | to;                    // the top 4 bits are not ours
    for (u32 k = 0; k < disk.fats; k++) sd_write(held + k * disk.length, part);
}
// PROPERLY, bit 27 of entry 1, says: the card was put away properly. mv takes it away while a file has two names, and a computer
// does the same as long as it uses the card. If it was already gone when we came, two names may share one chain:
// then no cluster is given back before a computer has checked the card. Nothing is lost by that, only room
static int doubt(void) {
    static int known, is;
    if (!known) known = 1, is = !(next(1) & PROPERLY);
    return is;
}
static void in_order(int yes) { if (!doubt()) set(1, yes ? next(1) | PROPERLY : next(1) & ~PROPERLY); }

static u32 take(void) {                             // a free cluster, marked as the end of a chain; 0: the card is full
    static u32 c = 1;                               // the last one that was taken: the search goes on behind it, once around the card
    for (u32 n = 2; n <= disk.last; n++) {
        c = good(c + 1) ? c + 1 : 2;
        if (!next(c)) { set(c, 0x0FFFFFFF); return c; }
    }
    return 0;
}
static void give_back(u32 c) {                      // the whole chain. A circle ends too: it comes to a cluster that is 0 by now
    if (doubt()) return;
    while (good(c) && c != disk.root) {
        u32 n = next(c);
        if (!n) break;
        set(c, 0);
        c = n;
    }
}

// A chain on a damaged card may go in a circle. "mark" is a cluster seen before; it moves on after 1, 2, 4, 8 ... steps,
// so a circle of any length comes back to it (Brent's way)
struct chain { u32 now, mark, steps, span, broken; };
static void begin(struct chain *c, u32 first) {
    c->broken = first && !good(first);
    c->now = c->mark = c->broken ? 0 : first; c->steps = 0; c->span = 1;
}
static void follow(struct chain *c) {
    u32 n = next(c->now);
    if (n >= 0x0FFFFFF8) n = 0;                     // the proper end
    else if (!good(n) || n == c->mark) c->broken = 1, n = 0;
    else if (++c->steps == c->span) c->mark = n, c->span *= 2, c->steps = 0;
    c->now = n;
}

// ---- the places of a directory, one after another. A place is written as block * 16 + number in the block

struct walk { struct chain c; u32 i, count, last; };
static void open_at(struct walk *w, u32 cluster) { begin(&w->c, cluster); w->i = w->count = 0; w->last = cluster; }
static u64 step(struct walk *w) {                   // the next place; 0: there is none
    if (w->c.now && w->i == disk.per * 16) { follow(&w->c); w->i = 0; }
    if (!w->c.now || w->count == ENTRIES) return 0;
    u64 s = (u64)(place(w->c.now) + w->i / 16) << 4 | w->i % 16;
    w->last = w->c.now; w->i++; w->count++;
    return s;
}
static struct entry *entry_at(u64 s) { return (struct entry *)(block(s >> 4) + (s & 15) * 32); }

// ---- names

static const u8 letter_at[13] = { 1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30 };    // where a long entry has its letters
static u8 checksum(const char *eleven) {            // ties the long entries to their short one
    u8 s = 0;
    for (int i = 0; i < 11; i++) s = (u8)((s >> 1 | s << 7) + (u8)eleven[i]);
    return s;
}
static void utf8(const u16 *from, char *to) {       // UTF-16, ended by 0, to UTF-8
    while (*from) {
        u32 c = *from++;
        if (c >= 0xD800 && c < 0xDC00 && *from >= 0xDC00 && *from < 0xE000) c = 0x10000 + ((c - 0xD800) << 10) + (*from++ - 0xDC00);
        else if (c >= 0xD800 && c < 0xE000) c = '?';                        // half of a pair
        if (c < 0x80) *to++ = c;
        else if (c < 0x800) *to++ = 0xC0 | c >> 6, *to++ = 0x80 | (c & 63);
        else if (c < 0x10000) *to++ = 0xE0 | c >> 12, *to++ = 0x80 | (c >> 6 & 63), *to++ = 0x80 | (c & 63);
        else *to++ = 0xF0 | c >> 18, *to++ = 0x80 | (c >> 12 & 63), *to++ = 0x80 | (c >> 6 & 63), *to++ = 0x80 | (c & 63);
    }
    *to = 0;
}
static int utf16(const char *from, u16 *to) {       // how many letters of 16 bit; -1: not UTF-8, or more than 255
    const u8 *s = (const u8 *)from;
    int n = 0;
    while (*s) {
        u32 c = *s++, more = c < 0x80 ? 0 : c >> 5 == 6 ? 1 : c >> 4 == 14 ? 2 : c >> 3 == 30 ? 3 : 4;
        if (more == 4) return -1;
        u32 least = more == 0 ? 0 : more == 1 ? 0x80 : more == 2 ? 0x800 : 0x10000;
        if (more) c &= 0x3F >> more;
        while (more--) { if ((*s & 0xC0) != 0x80) return -1; c = c << 6 | (*s++ & 63); }
        if (c < least || c > 0x10FFFF) return -1;   // more bytes than the letter needs could hide a '/'
        if (n + (c > 0xFFFF) >= 255) return -1;
        if (c > 0xFFFF) to[n++] = 0xD800 | (c - 0x10000) >> 10, c = 0xDC00 | (c & 0x3FF);
        to[n++] = c;
    }
    to[n] = 0;
    return n;
}

struct item {                                       // one file or directory, as it was found
    char name[NAME], brief[13];                     // the long name (or the short one), and "NOTE~1.TXT"
    u32 slots; u64 slot[SLOTS];                     // its places; the short entry is the last one
    struct entry e;
};
static void brief_name(const struct entry *e, char *to) {                   // "NOTE    TXT" is "NOTE.TXT"
    for (int i = 0; i < 11; i++) {
        u8 c = e->name[i];
        if (i == 8 && c != ' ') *to++ = '.';
        if (c != ' ') *to++ = c == 0x05 || c >= 0x80 || c < 0x20 ? '?' : c;  // 0x05 stands for 0xE5, which would mean "deleted"
    }
    *to = 0;
}
static u16 heard[261], spelled[256];                // a long name that is read; one that is to be written

static int read_item(struct walk *w, struct item *it) {                     // the next file or directory; 0: no more
    u32 want = 0, sum = 0;                          // which long entry comes next, and for which short one
    it->slots = 0;
    for (u64 s; (s = step(w));) {
        struct entry *e = entry_at(s);
        const u8 *b = (const u8 *)e;
        if (!b[0]) return 0;                        // 0: nothing was ever written from here on
        if (b[0] == 0xE5) { it->slots = 0; continue; }                      // deleted
        if ((e->kind & 0x3F) == 0x0F) {             // a long entry. The last part of the name stands first, marked 0x40
            u32 n = b[0] & 0x1F;
            if ((b[0] & 0x40) && n && n <= 20) { it->slots = 0; sum = b[13]; fill(heard, 0, sizeof heard); }
            else if (!it->slots || !n || n != want || b[13] != sum) { it->slots = 0; continue; }
            for (int k = 0; k < 13; k++) { u16 c = two(b + letter_at[k]); heard[(n - 1) * 13 + k] = c == 0xFFFF ? 0 : c; }
            it->slot[it->slots++] = s; want = n - 1;
            continue;
        }
        if (e->kind & 0x08) { it->slots = 0; continue; }                    // the label of the card
        int named = it->slots && !want && sum == checksum(e->name);         // else the long entries belong to no one
        if (!named) it->slots = 0;
        it->slot[it->slots++] = s;
        copy(&it->e, e, 32);
        brief_name(&it->e, it->brief);
        if (named) { utf8(heard, it->name); return 1; }
        copy(it->name, it->brief, 13);              // no long name: two bits say which part is in small letters
        for (u32 i = 0, dot = 0; it->name[i]; i++) {
            if (it->name[i] == '.') dot = 1;
            else if (it->name[i] >= 'A' && it->name[i] <= 'Z' && (it->e.other[0] & (dot ? 0x10 : 0x08))) it->name[i] += 32;
        }
        return 1;
    }
    return 0;
}
static int lookup(u32 dir, const char *name, struct item *it) {             // 1: found, 0: not there, -1: the chain is broken
    struct walk w;
    open_at(&w, dir);
    while (read_item(&w, it))
        if (!is_dot(it->brief) && (alike(it->name, name) || alike(it->brief, name))) return 1;
    return w.c.broken ? -1 : 0;
}

// ---- making an entry

static int allowed(const char *name) {              // may a file be called so?
    u32 n = length(name);
    if (!n || is_dot(name) || name[n - 1] == ' ' || name[n - 1] == '.') return 0;    // other systems drop these two at the end
    for (const char *s = name; *s; s++) {
        if ((u8)*s < 0x20) return 0;
        for (const char *no = "\\/:*?\"<>|"; *no; no++) if (*s == *no) return 0;
    }
    return utf16(name, spelled) > 0;
}
// the short name for this one. 0: it is the name itself, 1: only the letters' size differs, 2: something is lost
static int shorten(const char *name, char *eleven) {
    u32 n = length(name), dot = n, lost = 0, small = 0, i = 0;
    for (u32 k = n; k-- > 1;) if (name[k] == '.') { dot = k; break; }
    fill(eleven, ' ', 11);
    for (u32 k = 0; k < n; k++) {
        u8 c = name[k];
        if (k == dot) { i = 8; continue; }
        if ((c & 0xC0) == 0x80) continue;           // one '_' for one letter, not one for each of its bytes
        if (c == ' ' || c == '.') { lost = 1; continue; }
        if (c >= 'a' && c <= 'z') small = 1, c -= 32;
        int fine = (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
        for (const char *s = "!#$%&'()-@^_`{}~"; *s; s++) fine |= c == (u8)*s;
        if (!fine) c = '_', lost = 1;
        if (i < (k < dot ? 8 : 11)) eleven[i++] = c; else lost = 1;
    }
    return lost ? 2 : small;
}
static int brief_taken(u32 dir, const char *eleven) {
    struct walk w;
    open_at(&w, dir);
    for (u64 s; (s = step(&w));) {
        struct entry *e = entry_at(s);
        if (!e->name[0]) break;
        if ((u8)e->name[0] == 0xE5 || (e->kind & 0x08)) continue;           // deleted, long, the label
        int k = 0;
        while (k < 11 && e->name[k] == eleven[k]) k++;
        if (k == 11) return 1;
    }
    return 0;
}
static void number(u32 dir, char *eleven) {         // "LONGNA~1.TXT", then ~2 ... until no other entry here has it
    char stem[8], digits[8];
    u32 long_ = 0;
    copy(stem, eleven, 8);
    while (long_ < 8 && stem[long_] != ' ') long_++;
    for (u32 n = 1; n < 1000000; n++) {             // the directory has fewer entries than that
        u32 d = 0, m = n, k = 0;
        do digits[d++] = '0' + m % 10, m /= 10; while (m);
        u32 front = long_ < 7 - d ? long_ : 7 - d;
        while (k < front) eleven[k] = stem[k], k++;
        eleven[k++] = '~';
        while (d) eleven[k++] = digits[--d];
        while (k < 8) eleven[k++] = ' ';
        if (!brief_taken(dir, eleven)) return;
    }
}
static const u8 nothing_at_all[512] BUFFER;
static int room(u32 dir, u32 need, u64 *slot) {     // so many free places in one row; the directory grows if it has to
    for (;;) {
        struct walk w;
        u32 row_of = 0;
        open_at(&w, dir);
        for (u64 s; (s = step(&w));) {
            u8 first = entry_at(s)->name[0];
            if (first && first != 0xE5) { row_of = 0; continue; }
            slot[row_of++] = s;
            if (row_of == need) return 1;
        }
        if (w.c.broken || w.count + disk.per * 16 > ENTRIES) return 0;
        u32 c = take();
        if (!c) return 0;
        for (u32 k = 0; k < disk.per; k++) put_block(place(c) + k, nothing_at_all);     // empty first,
        set(w.last, c);                             // only then part of the directory
    }
}
static void describe(struct entry *e, u32 kind, u32 first, u32 size) {
    e->kind = kind; e->high = first >> 16; e->low = first; e->size = size; e->date = DATE;
}
static const char *add(u32 dir, const char *name, u32 kind, u32 first, u32 size) {      // 0: done, else what is wrong
    char eleven[11];
    u64 slot[SLOTS];
    if (!allowed(name)) return "bad name";          // this also writes "spelled"
    int lost = shorten(name, eleven), letters = utf16(name, spelled);
    u32 parts = lost ? (letters + 12) / 13 : 0;     // long entries, 13 letters each
    if (lost == 2 || (lost == 1 && brief_taken(dir, eleven))) number(dir, eleven);
    if (!room(dir, parts + 1, slot)) return "no room";
    for (u32 i = 0; i <= parts; i++) {              // in the order of the card: the short entry, which counts, is written last
        struct entry *e = entry_at(slot[i]);
        u8 *b = (u8 *)e;
        fill(b, 0, 32);
        if (i < parts) {
            u32 n = parts - i;
            b[0] = n | (i ? 0 : 0x40); b[11] = 0x0F; b[13] = checksum(eleven);
            for (int k = 0; k < 13; k++) {
                int j = (n - 1) * 13 + k;
                u16 c = j < letters ? spelled[j] : j == letters ? 0 : 0xFFFF;
                b[letter_at[k]] = c; b[letter_at[k] + 1] = c >> 8;
            }
        } else {
            copy(e->name, eleven, 11);
            describe(e, kind, first, size);
            e->other[4] = e->other[6] = DATE & 255; e->other[5] = e->other[7] = DATE >> 8;  // made, and last read
        }
        if (i == parts || slot[i + 1] >> 4 != slot[i] >> 4) keep();
    }
    return 0;
}
static void erase(const struct item *it) {          // the short entry first: from that moment the file is gone, as a whole
    for (u32 i = it->slots; i--;) {
        *(u8 *)entry_at(it->slot[i]) = 0xE5;
        if (!i || it->slot[i - 1] >> 4 != it->slot[i] >> 4) keep();
    }
}

// ---- paths

struct spot {                                       // where a path leads
    u32 trail[DEEP], depth;                         // the directories from the root down to the one reached
    char full[PATH];                                // its path, spelled as on the card; "" is the root
    char leaf[NAME];                                // the last word of the path; "" if the path is that directory itself
    int found; struct item it;                      // is there something of that name, and what
};
static char cwd[PATH];                              // the directory we are in; "" is the root

static u32 here_(const struct spot *s) { return s->trail[s->depth]; }
static const char *enter(struct spot *s, const char *name) {
    if (lookup(here_(s), name, &s->it) != 1 || !(s->it.e.kind & 0x10) || !good(cluster_of(&s->it.e))) return "no such directory";
    u32 n = length(s->full), m = length(s->it.name);
    if (s->depth + 1 == DEEP || n + m + 2 > PATH) return "too deep";
    s->full[n] = '/'; copy(s->full + n + 1, s->it.name, m + 1);
    s->trail[++s->depth] = cluster_of(&s->it.e);
    return 0;
}
static const char *go(struct spot *s, const char *path, int keep_last) {
    while (*path) {
        u32 n = 0;
        while (*path == '/') path++;
        while (*path && *path != '/') { if (n == NAME - 1) return "bad name"; s->leaf[n++] = *path++; }
        s->leaf[n] = 0;
        while (*path == '/') path++;
        if (!n || (s->leaf[0] == '.' && !s->leaf[1])) { s->leaf[0] = 0; continue; }
        if (is_dot(s->leaf)) {                      // "..": one directory back
            if (s->depth) { s->depth--; u32 k = length(s->full); while (k && s->full[--k] != '/') {} s->full[k] = 0; }
            s->leaf[0] = 0; continue;
        }
        if (keep_last && !*path) return 0;
        const char *wrong = enter(s, s->leaf);
        if (wrong) return wrong;
        s->leaf[0] = 0;
    }
    return 0;
}
static const char *resolve(const char *path, struct spot *s) {              // as far as the last word, and is that there?
    const char *wrong = 0;
    s->depth = 0; s->trail[0] = disk.root; s->full[0] = s->leaf[0] = 0; s->found = 0;
    if (*path != '/') wrong = go(s, cwd, 0);
    if (!wrong) wrong = go(s, path, 1);
    if (wrong || !s->leaf[0]) return wrong;
    int r = lookup(here_(s), s->leaf, &s->it);
    s->found = r == 1;
    return r < 0 ? "broken chain" : 0;
}
static const char *directory(const char *path, struct spot *s) {            // the path has to be a directory
    const char *wrong = resolve(path, s);
    if (!wrong && s->leaf[0]) wrong = enter(s, s->leaf), s->leaf[0] = 0;
    return wrong;
}
static int under_us(const struct spot *s) {         // is this the directory we are in, or one above it?
    const char *c = cwd, *p = s->full;
    while (*p && *c == *p) c++, p++;
    if (*p || *c++ != '/') return 0;
    for (p = s->it.name; *p && *c == *p; p++) c++;
    return !*p && (!*c || *c == '/');
}

// ---- what can be done with them. 0: done, else what is wrong

static struct spot from, to;
static u8 sector[512] BUFFER;                       // a block of a file

static const char *load(const char *path, u8 *into, u32 limit, u32 *size) {
    const char *wrong = resolve(path, &from);
    if (wrong) return wrong;
    if (!from.leaf[0] || (from.found && (from.it.e.kind & 0x10))) return "is a directory";
    if (!from.found) return "no such file";
    u32 left = from.it.e.size;
    struct chain c;
    if (left > limit) return "too big";
    *size = left;
    for (begin(&c, cluster_of(&from.it.e)); c.now; follow(&c)) {}            // the whole chain first: a circle is seen before a byte is believed
    if (c.broken) return "broken chain";
    for (begin(&c, cluster_of(&from.it.e)); c.now && left; follow(&c))
        for (u32 k = 0; k < disk.per && left; k++) {
            u32 n = left < 512 ? left : 512;
            sd_read(place(c.now) + k, sector);
            copy(into, sector, n); into += n; left -= n;
        }
    return left ? "broken chain" : 0;               // shorter than its size says, or a circle
}
// the new text goes into free clusters; one write of one block then moves the file from the old text to the new one
static const char *save(const char *path, const u8 *text, u32 size) {
    const char *wrong = resolve(path, &to);
    if (wrong) return wrong;
    if (!to.leaf[0] || (to.found && (to.it.e.kind & 0x10))) return "is a directory";
    if (to.found && (to.it.e.kind & 0x01)) return "read-only";
    if (!to.found && !allowed(to.leaf)) return "bad name";
    u32 first = 0, now = 0, left = size;
    while (left) {
        u32 c = take();
        if (!c) { give_back(first); return "no room"; }
        if (now) set(now, c); else first = c;
        now = c;
        for (u32 k = 0; k < disk.per && left; k++) {
            u32 n = left < 512 ? left : 512;
            fill(sector, 0, 512); copy(sector, text, n);
            put_block(place(c) + k, sector);
            text += n; left -= n;
        }
    }
    if (!to.found) {
        wrong = add(here_(&to), to.leaf, 0x20, first, size);
        if (wrong) give_back(first);
        return wrong;
    }
    u64 s = to.it.slot[to.it.slots - 1];            // its short entry; the long ones stay as they are
    describe(entry_at(s), to.it.e.kind | 0x20, first, size);
    keep();
    give_back(cluster_of(&to.it.e));                // last: the old text is free again
    return 0;
}
static const char *make_directory(const char *path) {
    const char *wrong = resolve(path, &to);
    if (wrong) return wrong;
    if (!to.leaf[0] || to.found) return "exists";
    if (!allowed(to.leaf)) return "bad name";
    u32 c = take(), parent = here_(&to) == disk.root ? 0 : here_(&to);      // ".." says 0 for the root
    if (!c) return "no room";
    for (u32 k = 1; k < disk.per; k++) put_block(place(c) + k, nothing_at_all);
    struct entry *e = (struct entry *)block(place(c));
    fill(e, 0, 512);
    fill(e[0].name, ' ', 11); e[0].name[0] = '.'; describe(&e[0], 0x10, c, 0);
    fill(e[1].name, ' ', 11); e[1].name[0] = e[1].name[1] = '.'; describe(&e[1], 0x10, parent, 0);
    keep();
    wrong = add(here_(&to), to.leaf, 0x10, c, 0);
    if (wrong) give_back(c);
    return wrong;
}
static const char *empty_directory(u32 dir, struct item *it) {
    struct walk w;
    open_at(&w, dir);
    while (read_item(&w, it)) if (!is_dot(it->brief)) return "not empty";
    return w.c.broken ? "broken chain" : 0;
}
static const char *take_away(const char *path, int a_directory) {           // rm and rmdir
    const char *wrong = resolve(path, &from);
    if (wrong) return wrong;
    if (!from.leaf[0]) return a_directory ? "name it from outside" : "is a directory";
    if (!from.found) return a_directory ? "no such directory" : "no such file";
    int is = !!(from.it.e.kind & 0x10);
    if (is != a_directory) return is ? "is a directory" : "not a directory";
    if (from.it.e.kind & 0x01) return "read-only";
    u32 first = cluster_of(&from.it.e);
    if (a_directory) {
        if (under_us(&from)) return "we are in it";
        if ((wrong = empty_directory(first, &to.it))) return wrong;
    }
    erase(&from.it);                                // the name first,
    give_back(first);                               // then its clusters: a cut in between loses no file
    return 0;
}
// the new name is written before the old one goes. A power cut in between leaves both names for the same clusters, and in_order(0)
static const char *move(const char *old, const char *new_) {
    const char *wrong = resolve(old, &from);
    if (wrong) return wrong;
    if (!from.leaf[0]) return "name it from outside";
    if (!from.found) return "no such file";
    if ((wrong = resolve(new_, &to))) return wrong;
    u64 itself = from.it.slot[from.it.slots - 1];
    const char *name = to.leaf;
    if (!to.leaf[0]) name = from.it.name;           // into that directory, with the name it has
    else if (to.found && (to.it.e.kind & 0x10) && to.it.slot[to.it.slots - 1] != itself) {
        if ((wrong = enter(&to, to.leaf))) return wrong;
        name = from.it.name;
    }
    u32 dir = here_(&to), first = cluster_of(&from.it.e), is = from.it.e.kind & 0x10;
    int r = lookup(dir, name, &to.it);
    if (r < 0) return "broken chain";
    if (r && to.it.slot[to.it.slots - 1] != itself) return "exists";        // nothing is written over
    if (is) {
        if (under_us(&from)) return "we are in it";
        for (u32 i = 0; i <= to.depth; i++) if (to.trail[i] == first) return "into itself";
    }
    in_order(0);
    if ((wrong = add(dir, name, from.it.e.kind, first, from.it.e.size))) { in_order(1); return wrong; }
    if (is && good(first)) {                        // its ".." has to say where it is now
        struct entry *e = (struct entry *)block(place(first)) + 1;
        if (e->name[0] == '.' && e->name[1] == '.') { describe(e, e->kind, dir == disk.root ? 0 : dir, 0); keep(); }
    }
    erase(&from.it);
    in_order(1);
    return 0;
}
