// utf8.h: bytes come one by one, code points go out. Broken input gives U+FFFD and never eats the next letter
struct utf8 { u32 code, need, low, high; };             // need: how many bytes are still missing

static void utf8_byte(struct utf8 *u, u8 b, void (*out)(u32)) {
    if (u->need) {
        if (b >= u->low && b <= u->high) {              // the byte that was expected
            u->code = u->code << 6 | (b & 0x3F); u->low = 0x80; u->high = 0xBF;
            if (!--u->need) out(u->code);
            return;
        }
        u->need = 0; out(0xFFFD);                       // cut short. b is looked at again, as a new start
    }
    u->low = 0x80; u->high = 0xBF;                      // the limits for the second byte
    if (b < 0x80) out(b);
    else if (b >= 0xC2 && b <= 0xDF) { u->need = 1; u->code = b & 0x1F; }
    else if (b >= 0xE0 && b <= 0xEF) {
        u->need = 2; u->code = b & 0x0F;
        if (b == 0xE0) u->low = 0xA0;                   // lower would be a longer way to write a small number
        if (b == 0xED) u->high = 0x9F;                  // higher would be half of a UTF-16 pair
    } else if (b >= 0xF0 && b <= 0xF4) {
        u->need = 3; u->code = b & 0x07;
        if (b == 0xF0) u->low = 0x90;
        if (b == 0xF4) u->high = 0x8F;                  // nothing above U+10FFFF
    } else out(0xFFFD);                                 // 80 to C1 and F5 to FF can not start a letter
}
static void utf8_end(struct utf8 *u, void (*out)(u32)) { if (u->need) { u->need = 0; out(0xFFFD); } }
