// what the programs in C share: registers, the UART, the way down to EL1. They begin in start.S
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned u32; typedef unsigned long u64;
#define REG(a) (*(volatile u32 *)(u64)(a))
enum {                                          // each controller answers at an address of its own
    MAILBOX = 0x3F00B880, GPIO = 0x3F200000,
    UART = 0x3F201000, SPI = 0x3F204000, I2C = 0x3F804000,
    EMMC = 0x3F300000, USB = 0x3F980000
};
#define GPFSEL(n) REG(GPIO + 4 * (n))
#define BUFFER __attribute__((aligned(16)))     // memory that a device or the FAT reads in words

static void put(char c) { while (REG(UART + 0x18) & 1 << 5) {} REG(UART) = c; }         // FR, TXFF = 1: full
static void say(const char *s) { while (*s) put(*s++); }
static void hex(u64 v, int digits) { while (digits--) put("0123456789abcdef"[v >> (digits * 4) & 15]); }
static void uart_on(void) {
    GPFSEL(1) = (GPFSEL(1) & ~(0x3F << 12)) | 4 << 12 | 4 << 15;                        // pins 14 and 15 = ALT0
    GPFSEL(3) &= ~(0x3F << 6);                  // pins 32 and 33 = input: on the board Bluetooth would share this UART
    REG(GPIO + 0x94) = 2; for (int i = 0; i < 150; i++) (void)REG(GPIO);                // pin 15 (RX) is pulled up: with no cable it would read
    REG(GPIO + 0x98) = 1 << 15; for (int i = 0; i < 150; i++) (void)REG(GPIO);          // as a stream of zeros. These are the steps of the
    REG(GPIO + 0x94) = 0; REG(GPIO + 0x98) = 0;                                         // manual: GPPUD, wait, GPPUDCLK0, wait, take away
    REG(UART + 0x30) = 0; REG(UART + 0x24) = 26; REG(UART + 0x28) = 3; REG(UART + 0x2C) = 0x70; REG(UART + 0x30) = 0x301;
}

static u32 micros(void) { return REG(0x3F003004); }                                     // the system timer counts microseconds
static void rest(u32 us) { u32 begin = micros(); while (micros() - begin < us) {} }

static void to_el1(void) {                      // from EL2 down to EL1; the next line runs there
    __asm__ volatile(
        "msr cnthctl_el2, %3\n"                 // EL1 may use the timer
        "msr hcr_el2, %0\n"                     // EL1 is AArch64
        "msr sctlr_el1, %1\n"                   // its MMU and caches are off
        "msr spsr_el2, %2\n"                    // eret goes to EL1, interrupts held back
        "mov x9, sp\n msr sp_el1, x9\n"
        "adr x9, 1f\n msr elr_el2, x9\n"
        "eret\n1:"
        :: "r"(1UL << 31), "r"(0x30D00800UL), "r"(0x3C5UL), "r"(3UL) : "x9", "memory");
}
