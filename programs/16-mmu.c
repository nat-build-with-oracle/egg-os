// 16: pages, a map for the addresses, the caches. The UART still works; an address that is not in the map gives a data abort
#include "pi.h"
#include "mmu.h"

void fault(u64 *x, u64 why, u64 where) {
    say("class "); hex(why >> 26, 2); say(" at "); hex(where, 8); say("\n");
    for (;;) __asm__("wfe");
}
void main(void) {
    u64 on, table, page, again;
    to_el1(); uart_on(); map_all(); mmu_on();
    __asm__("mrs %0, sctlr_el1" : "=r"(on));
    say("mmu "); hex(on & 1, 1); say(" cache "); hex(on >> 2 & 1, 1); say("\n");

    table = page_alloc(); page = page_alloc();
    page_free(table); again = page_alloc();         // the first one is free again, so it comes back
    say("page "); hex(page, 6); say(again == table ? " same\n" : " other\n");
    page_free(table);

    map(0x403000, page);
    REG(0x403010) = 0x12345678;                     // written with the virtual address
    say("0x403010 is "); hex(page + 0x10, 6); say(": "); hex(REG(page + 0x10), 8); say("\n");
    REG(0x404000) = 1;                              // the next page is not in the map
    say("no abort\n");
}
