// sd.h: the SD card through the EMMC controller, in blocks of 512 byte
#define BLOCKS    REG(EMMC + 0x04)
#define ARGUMENT  REG(EMMC + 0x08)
#define COMMAND   REG(EMMC + 0x0C)
#define RESPONSE  REG(EMMC + 0x10)
#define DATA      REG(EMMC + 0x20)
#define STATUS    REG(EMMC + 0x24)
#define CONTROL1  REG(EMMC + 0x2C)
#define INTERRUPT REG(EMMC + 0x30)
#define SHOWN     REG(EMMC + 0x34)
static u32 unit;                                    // a card up to 2 GB counts in bytes, a bigger one in blocks

// The controller of the real chip can lose a write that follows another one within two clocks of the card
// (Linux, sdhci-iproc.c, does the same). DATA is not touched by this. QEMU loses nothing
static void spaced(void) { rest(70); }

static u32 command(u32 code, u32 argument) {
    while (STATUS & 3) {}                           // a command or data is on its way
    if (code == 0x37020000) rest(10000);            // before CMD55: a card that starts up is not asked without a pause
    spaced(); INTERRUPT = INTERRUPT; spaced();      // forget what was before; BLOCKS may just have been written
    ARGUMENT = argument; spaced(); COMMAND = code; spaced();
    while (!(INTERRUPT & 0x8001)) {}                // done, or an error
    if (!code) rest(2000);                          // after CMD0 the card needs a moment
    return RESPONSE;
}
static u32 sd_on(void) {                            // gives back what the card said to CMD8
    u32 r, volt;
    GPFSEL(4) |= 0x3F << 24; GPFSEL(5) |= 0xFFF;    // pins 48 to 53 = 111 = ALT3: the card belongs to the EMMC controller
    GPFSEL(3) &= ~(0x3FFFF << 12);                  // pins 34 to 39 = input: the WiFi chip must not be on the same controller
    CONTROL1 = 1 << 24; while (CONTROL1 >> 24 & 1) {}                       // reset the controller
    SHOWN = 0xFFFFFFFF; spaced();
    CONTROL1 = 0xE << 16 | 0x40 << 8 | 1 << 6 | 1; while (!(CONTROL1 & 2)) {}   // clock / (2 * 320): at most 400 kHz for the start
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
    command(0x07030000, r);                         // CMD7: this card is chosen
    command(0x10020000, 512);                       // CMD16
    return volt;
}
static void sd_read(u32 block, void *to) {
    u32 *w = to;
    while (STATUS & 2) {}
    BLOCKS = 1 << 16 | 512;                         // one block of 512 byte
    command(0x11220010, block * unit);              // CMD17
    while (!(INTERRUPT & 0x20)) {}                  // the data is there
    for (int i = 0; i < 128; i++) w[i] = DATA;
}
static void sd_write(u32 block, const void *from) {
    const u32 *w = from;
    while (STATUS & 2) {}
    BLOCKS = 1 << 16 | 512;
    command(0x18220000, block * unit);              // CMD24
    while (!(INTERRUPT & 0x10)) {}                  // there is room for the data
    for (int i = 0; i < 128; i++) DATA = w[i];
    while (!(INTERRUPT & 2)) {}                     // the card has written it
}
