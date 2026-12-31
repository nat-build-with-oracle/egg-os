// 19: USB keyboards, at the port of the board or behind hubs, plugged and unplugged at any time. The simple one is 19-usb.c
#include "pi.h"
#include "screen.h"
#include "usb.h"

static struct keys { u8 before[8], held; u32 again; } keys[DEVICES];       // of each keyboard: the last report, the key that repeats
static int caps;

static char letter(u8 code, int shift) {            // a US keyboard. The codes are those of the HID usage tables
    if (code >= 0x04 && code <= 0x1D) return (shift ^ caps ? 'A' : 'a') + code - 0x04;
    if (code >= 0x1E && code <= 0x38) return (shift ? "!@#$%^&*()\n\0\b\t _+{}|~:\"~<>?" : "1234567890\n\0\b\t -=[]\\#;'`,./")[code - 0x1E];
    if (code >= 0x54 && code <= 0x63) return "/*-+\n1234567890."[code - 0x54];       // the number block
    return 0;
}
static void type(u8 code, u8 modifiers) {
    char c = letter(code, (modifiers & 0x22) != 0); // bit 1 left Shift, bit 5 right Shift
    if (c == '\b') { say("\b \b"); print_char('\b'); }      // the terminal has to overwrite the letter itself
    else if (c) tell(c);
}
static void report(struct keys *k, const u8 *now) { // byte 0: Shift, Ctrl, Alt. Byte 2 to 7: the keys that are down
    if (now[2] == 1) return;                        // too many keys at once: the report says nothing
    int still = 0;
    for (int i = 2; i < 8; i++) {
        int was = 0;
        for (int j = 2; j < 8; j++) was |= now[i] == k->before[j];
        still |= now[i] == k->held;
        if (!now[i] || was) continue;               // not a key that was not down before
        if (now[i] == 0x39) { caps ^= 1; continue; }
        type(now[i], now[0]);
        k->held = now[i]; k->again = micros() + 500000; still = 1;          // it repeats after half a second
    }
    if (!still) k->held = 0;
    for (int i = 0; i < 8; i++) k->before[i] = now[i];
}

void main(void) {
    uart_on(); screen_on(); usb_on();
    tells("USB keyboard\n");
    for (;;) {
        root_port();
        for (int i = 0; i < DEVICES; i++) {
            struct device *d = &devices[i]; struct keys *k = &keys[i];
            if (!d->used) continue;
            if (d->fresh) { d->fresh = 0; k->held = 0; for (int j = 0; j < 8; j++) k->before[j] = 0; }    // another keyboard
            if (k->held && (int)(micros() - k->again) >= 0) { type(k->held, k->before[0]); k->again += 50000; }    // 20 a second
            if (!d->ep || (int)(micros() - d->next) < 0) continue;          // not yet: the device says how often
            d->next = micros() + d->every;
            if (d->kind == HUB) hub_changes(d);
            else { u8 now[8]; if (poll(d, now, 8) >= 8) report(k, now); }       // a shorter one is only a part
        }
    }
}
