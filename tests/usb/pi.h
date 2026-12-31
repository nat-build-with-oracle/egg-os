// The pi.h of the model: the same names as programs/pi.h, but a register is an object that asks the model.
// This is why the test is compiled as C++: in C nobody can see whether REG(x) is read or written, and a DWC2 register does different
// things for the two. The code of usb.h means the same in both languages
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned u32; typedef unsigned long u64;
static u32 reg_read(u32 a);
static void reg_write(u32 a, u32 v);
struct Reg {
    u32 a; bool used;
    Reg(u64 at) : a(at), used(false) {}
    ~Reg() { if (!used) reg_read(a); }              // (void)REG(x) is a read, too
    operator u32() { used = true; return reg_read(a); }
    void operator=(u32 v) { used = true; reg_write(a, v); }
    void operator|=(u32 v) { used = true; reg_write(a, reg_read(a) | v); }
    void operator&=(u32 v) { used = true; reg_write(a, reg_read(a) & v); }
};
#define REG(a) Reg((u64)(a))
enum { MAILBOX = 0x3F00B880, USB = 0x3F980000 };
#define BUFFER __attribute__((aligned(16)))

static void put(char c);                            // the serial line: the model keeps what it says
static u32 micros(void);                            // virtual time
static void rest(u32 us);
static void uart_on(void) {}
static void say(const char *s) { while (*s) put(*s++); }
