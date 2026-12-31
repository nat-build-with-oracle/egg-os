// board.c: the real sd.h, fat.h and tree.h of Egg OS, unchanged, compiled for this computer. run.py puts "pi-pc.h" here: pi.h
// up to to_el1(), with one line changed: REG() leads into regs[] of model.c. tree.h comes from the folder under test
#include "pi-pc.h"
#include "tree.h"

const char *act(char what, const char *a, const char *b, u8 *text, u32 *size, u32 room) {       // 0: done, else what is said to the user
    struct entry *e;
    switch (what) {
    case 'o': { u32 volt = sd_on(); *size = volt; return 0; }
    case 'm': return fat_on() ? 0 : "no FAT32";
    case 'r': sd_read(*size, text); *size = 512; return 0;
    case 'w': sd_write(*size, text); return 0;
    case 'G': if (!(e = find(a))) return "no such file";                                        // fat.h: files in the root, names of 8 and 3
        if (e->size > room) return "too big";
        *size = e->size;
#ifdef READ_SAYS
        return file_read(e, text) ? 0 : "broken chain";
#else
        file_read(e, text); return 0;
#endif
    case 'P': return file_write(a, text, *size) ? 0 : "the card is full";
    case 'g': return load(a, text, room, size);                                                  // tree.h
    case 'p': return save(a, text, *size);
    case 'd': return make_directory(a);
    case 'x': return take_away(a, 0);
    case 'X': return take_away(a, 1);
    case 'v': return move(a, b);
    }
    return "?";
}
int card_is_bad(void) {
#ifdef HAS_BAD
    return sd_bad;
#else
    return 0;
#endif
}
