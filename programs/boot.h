// boot.h: a kernel from the card to 0x80000, its checksum, the jump; and the watchdog
#define KERNEL 0x80000UL
#define HOME   0x1000000UL                          // here runs the bootloader itself
#define PM     0x3F100000

static u32 crc32(const u8 *p, u32 n) {
    u32 c = ~0;
    while (n--) { c ^= *p++; for (int i = 0; i < 8; i++) c = c >> 1 ^ (c & 1 ? 0xEDB88320 : 0); }
    return ~c;
}
static const char *load(const char *name) {         // 0: it lies at 0x80000 and is whole
    struct entry *e = find(name);
    if (!e) return "not on the card";
    u32 size = e->size;
    if (size < 8 || size > HOME - KERNEL - 0x10000) return "wrong size";       // below HOME lies our stack
    file_read(e, (void *)KERNEL);
    size -= 4;                                      // the last 4 byte of the file are the sum of the others
    if (crc32((u8 *)KERNEL, size) != four((u8 *)KERNEL + size)) return "wrong sum";
    return 0;
}
static void jump(void) {
    __asm__ volatile(
        "dsb sy\n ic iallu\n"                       // no old instructions from the cache
        "dsb sy\n isb\n"
        "br %0" :: "r"(KERNEL));
}

static void watchdog(u32 seconds) {                 // up to 15. Then the chip resets itself
    REG(PM + 0x24) = 0x5A000000 | seconds << 16;    // WDOG counts 65536 in a second
    REG(PM + 0x1C) = 0x5A000000 | 0x20;             // RSTC: a full reset at the end
}
static void watchdog_off(void) { REG(PM + 0x1C) = 0x5A000000 | 0x102; }
