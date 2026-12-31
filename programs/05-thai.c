// 05: Thai on the screen. It shows test words, then "echo" repeats what comes through the UART in UTF-8
#include "pi.h"
#include "thai-screen.h"
#include "thai-line.h"

static int begins(const char *word) {                   // does the typed line begin with these ASCII letters?
    u32 i = 0;
    for (; word[i]; i++) if (i >= length || typed[i] != (u32)word[i]) return 0;
    return i;
}
void main(void) {
    uart_on(); screen_on();
    thai_print("Egg OS: ภาษาไทยบนจอ\n"
               "ปี่ ฟ้า ญู ฐุ น้ำ กี่ ที่ ผู้ ใหญ่ เป็น ก็\n"
               "กขฃคฅฆงจฉชซฌญฎฏฐฑฒณดตถทธนบปผฝพฟภมยรฤลฦวศษสหฬอฮ\n"
               "ะ า เ แ โ ใ ไ ๆ ฯ ฿ ๐๑๒๓๔๕๖๗๘๙ ๏ ๚ ๛\n"
               "กั กิ กี กึ กื กุ กู กฺ ก็ ก่ ก้ ก๊ ก๋ ก์ กํ ก๎\n"
               "ปั่น ฝึก ฟื้น จุฬา กฎุ ปฏิ กตัญญู ฐาน สิทธิ์ นำ้ น้ำ คำ่\n"
               "The quick brown fox jumps over the lazy dog 0123456789 @#&%?\n"
               "broken bytes: \x80 \xC0\xAF \xE0\xB8! \xED\xA0\x80 \xFF.\n");
    for (;;) {
        thai_print("> "); read_line();
        u32 skip = begins("echo ");
        if (skip) { for (u32 i = skip; i < length; i++) thai_put(typed[i]); thai_put('\n'); }
        else if (begins("clear")) thai_clear();
        else if (length) thai_print("? try echo, clear\n");
    }
}
