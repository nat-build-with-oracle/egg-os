// mmu.h: which address leads where. Every address is itself, in blocks of 2 MB, until map() leads a page of 4 KB somewhere else
__asm__(".include \"vectors.inc\"\n.weak irq");               // no interrupts here
extern char vectors[];
static u64 l1[512] __attribute__((aligned(4096))), l2[512] __attribute__((aligned(4096)));
enum { VALID = 1, TABLE = 3, PAGE = 3, USED = 1 << 10 };
enum { RAM = 0 << 2 | 3 << 8, DEVICE = 1 << 2, USER = 1 << 6 };         // 0 and 1 are places in MAIR_EL1

static void map_all(void) {
    for (u64 i = 0; i < 512; i++)
        l2[i] = i << 21 | USED | VALID | (i < 504 ? RAM : DEVICE);      // from 0x3F000000 on: devices
    l1[0] = (u64)l2 | TABLE;
    l1[1] = 0x40000000 | USED | VALID | DEVICE;
}
static void mmu_on(void) {
    __asm__ volatile(
        "msr vbar_el1, %0\n"
        "msr mair_el1, %1\n"                        // 0: RAM, goes through the caches. 1: a device, never
        "msr tcr_el1, %2\n"                         // addresses of 39 bits, pages of 4 KB
        "msr ttbr0_el1, %3\n"                       // here lies the first table
        "dsb sy\n isb\n tlbi vmalle1\n ic iallu\n dsb sy\n isb\n"
        "mrs x9, sctlr_el1\n"
        "orr x9, x9, #1\n"                          // MMU
        "orr x9, x9, #4\n"                          // data cache
        "orr x9, x9, #0x1000\n"                     // instruction cache
        "msr sctlr_el1, x9\n isb"
        :: "r"(vectors), "r"(0xFFUL), "r"(25UL | 1 << 8 | 1 << 10 | 3 << 12 | 1 << 23), "r"(l1) : "x9", "memory");
}

// pages of 4 KB out of 2 MB of RAM
enum { POOL = 0x800000, PAGES = 512 };
static u8 used[PAGES];

static u64 page_alloc(void) {
    for (u32 i = 0; i < PAGES; i++) {
        if (used[i]) continue;
        used[i] = 1;
        u64 page = POOL + i * 4096;
        for (u32 k = 0; k < 4096; k += 8) *(volatile u64 *)(page + k) = 0;
        return page;
    }
    return 0;                                       // all are taken
}
static void page_free(u64 page) { used[(page - POOL) / 4096] = 0; }

static void map(u64 va, u64 pa) {                   // the page of this virtual address is that physical one
    u64 *entry = &l2[va >> 21 & 511];
    if ((*entry & 3) != TABLE) {                    // instead of a block of 2 MB: 512 pages, none of them mapped
        u64 table = page_alloc();
        if (!table) return;
        *entry = 0;                                 // no entry first, then the new one: a block may not become a table in one step
        __asm__ volatile("dsb sy\n tlbi vmalle1\n dsb sy\n isb");
        *entry = table | TABLE;
    }
    u64 *l3 = (u64 *)(*entry & ~4095UL);
    l3[va >> 12 & 511] = pa | USED | PAGE | RAM;
    __asm__ volatile("dsb sy\n tlbi vmalle1\n dsb sy\n isb");
}
