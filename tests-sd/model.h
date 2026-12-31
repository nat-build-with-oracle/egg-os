// model.h: what board.c and model.c share
#include <setjmp.h>
#include <stddef.h>
struct fault { char kind[12]; int index, from, times; };
struct model {
    double base, clock_ns;                          // the clock that comes into the controller, and one clock of the card
    int kind;                                       // the card. 0: none, 1: version 2, up to 2 GB, 2: high capacity (SDHC), 3: version 1
    int stick, crc_ready, strict_off, cold;         // see run.py: what no source says about this chip
    int reset_us, init_ms, busy_us, access_us;      // how long things take; init_ms -1: the card never comes up
    int patience, limit;                            // seconds without anything but looking; seconds for one action
    unsigned char *image; unsigned blocks;          // the card's memory
    struct fault fault[8]; int faults;
    unsigned commands, writes; int hung; unsigned long long begun;
};
extern struct model m;
extern unsigned regs[];
extern jmp_buf stopped;
// the places of regs[]: the same distances as in the chip, without the empty room between the devices
enum { TIMER_AT = 0, GPIO_AT = 0x1000, EMMC_AT = 0x2000, REGS = 0x3000 / 4 };
void model_start(const char *log);
void model_rest(void);
unsigned long long model_time(void);
int model_seen(int command);
