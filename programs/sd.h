// sd.h: the SD card through the EMMC controller, in blocks of 512 byte
#define BLOCKS    REG(EMMC + 0x04)
#define ARGUMENT  REG(EMMC + 0x08)
#define COMMAND   REG(EMMC + 0x0C)
#define RESPONSE  REG(EMMC + 0x10)
#define DATA      REG(EMMC + 0x20)
#define STATUS    REG(EMMC + 0x24)
#define CONTROL1  REG(EMMC + 0x2C)
#define SD_INTERRUPT REG(EMMC + 0x30)
#define SHOWN     REG(EMMC + 0x34)
static u32 unit;                                    // a card up to 2 GB counts in bytes, a bigger one in blocks
static int sd_bad;                                  // 1: the card gave no right answer. From then on it reads as zeros, and nothing is written

// The controller of the real chip can lose a write that follows another one within two clocks of the card
// (Linux, sdhci-iproc.c, does the same). DATA is not touched by this. QEMU loses nothing
static void spaced(void) { rest(70); }

static int comes(u32 bits) {                        // 1: this came. 0: an error (bit 15), or nothing for a second
    u32 begin = micros();
    while (!(SD_INTERRUPT & (bits | 0x8000))) if (micros() - begin > 1000000) return 0;
    return !(SD_INTERRUPT & 0x8000);
}
static void forget_error(void) {                    // after one the controller takes nothing new until both its halves are reset
    for (u32 half = 1 << 25; half <= 1 << 26; half <<= 1) {                 // the one for commands, the one for data
        spaced(); CONTROL1 |= half; spaced();
        for (u32 begin = micros(); CONTROL1 & half && micros() - begin < 100000; ) {}
    }
}
static u32 asked, rca;                              // how often CMD55 came since sd_on; rca: the number of the card
static u32 command(u32 code, u32 argument) {        // gives back what the card said; 0: nothing, or an error
    if (code == 0x37020000) { rest(10000); if (++asked > 100) sd_bad = 1; } // CMD55: a card that starts up is not asked without a pause, and has a second
    if (sd_bad) return ~0;                          // "ready", so nobody waits for it
    for (u32 begin = micros(); STATUS & 3; )        // a command or data is on its way
        if (micros() - begin > 1000000) { forget_error(); break; }
    spaced(); SD_INTERRUPT = SD_INTERRUPT; spaced();      // forget what was before; BLOCKS may just have been written
    ARGUMENT = argument; spaced(); COMMAND = code; spaced();
    int done = comes(1);
    if (!code) rest(2000);                          // after CMD0 the card needs a moment
    if (!done) forget_error();                      // the bit of the error stays in SD_INTERRUPT until the next command
    return done ? RESPONSE : 0;
}
static u32 sd_on(void) {                            // gives back what the card said to CMD8; sd_bad says whether there is one
    u32 r, volt;
    asked = 0; sd_bad = 0;
    GPFSEL(4) |= 0x3F << 24; GPFSEL(5) |= 0xFFF;    // pins 48 to 53 = 111 = ALT3: the card belongs to the EMMC controller
    GPFSEL(3) &= ~(0x3FFFF << 12);                  // pins 34 to 39 = input: the WiFi chip must not be on the same controller
    u32 begin = micros();
    CONTROL1 = 1 << 24; while (CONTROL1 >> 24 & 1 && micros() - begin < 100000) {}      // reset the controller
    spaced(); SHOWN = 0xFFFFFFFF; spaced();
    CONTROL1 = 0xE << 16 | 0x40 << 8 | 1 << 6 | 1;          // clock / (2 * 320): at most 400 kHz for the start
    while (!(CONTROL1 & 2) && micros() - begin < 200000) {}
    spaced(); CONTROL1 |= 4; rest(2000);            // the card gets its first clocks
    command(0x00000000, 0);                         // CMD0: reset the card
    volt = command(0x08020000, 0x1AA);              // CMD8: 3.3 V, all right?
    do {
        command(0x37020000, 0);                     // CMD55: the next one is an ACMD
        r = command(0x29020000, 0x40FF8000);        // ACMD41: ready?
    } while (!(r >> 31));
    unit = r >> 30 & 1 ? 1 : 512;
    command(0x02010000, 0);                         // CMD2: its name
    r = command(0x03020000, 0) & 0xFFFF0000;        // CMD3: its number, RCA
    rca = r; command(0x07030000, r);                            // CMD7: this card is chosen
    command(0x10020000, 512);                       // CMD16
    return volt;
}
static int read_once(u32 block, u32 *w) {
    BLOCKS = 1 << 16 | 512;                         // one block of 512 byte
    command(0x11220010, block * unit);              // CMD17
    if (!comes(0x20)) return 0;                     // the data is there
    for (int i = 0; i < 128; i++) w[i] = DATA;
    return comes(2);                                // and its checksum was right
}
static int write_once(u32 block, const u32 *w) {
    BLOCKS = 1 << 16 | 512;
    command(0x18220000, block * unit);              // CMD24
    if (!comes(0x10)) return 0;                     // there is room for the data
    for (int i = 0; i < 128; i++) DATA = w[i];
    if (!comes(2)) return 0;                        // the card is no longer busy
    return (command(0x0D020000, rca) & 0xE4381F00) == 0x900;             // CMD13: ready for the next one, and no error while it wrote
}
static void stop(void) {                            // CMD12: a card that still waits for data, or sends it, gives up
    forget_error(); command(0x0CC30000, 0);
    for (u32 begin = micros(); STATUS & 2 && micros() - begin < 1000000; ) {}                   // it may be busy after that
}
static void sd_read(u32 block, void *to) {          // three tries, then the card is bad
    for (int i = 0; i < 3 && !sd_bad; i++) { if (read_once(block, to)) return; stop(); }
    sd_bad = 1;
    for (int i = 0; i < 128; i++) ((u32 *)to)[i] = 0;                       // not what stood there before
}
static void sd_write(u32 block, const void *from) {
    for (int i = 0; i < 3 && !sd_bad; i++) { if (write_once(block, from)) return; stop(); }
    sd_bad = 1;
}
