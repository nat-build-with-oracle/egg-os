// thai-screen.h: Thai and ASCII on the screen. A cell is one letter with the marks above and below it
#include "screen.h"             // the picture itself: screen_on, box, base, pitch, column, row
#include "thai-font.h"
#include "utf8.h"
enum { THAI_COLUMNS = WIDTH / CELL_W, THAI_ROWS = HEIGHT / CELL_H, LOW_TONE = 5 };

struct cell { u32 letter, upper, lower, tone; };        // code points, 0 = none
static struct cell last, before_am;                     // the cell left of the cursor; the consonant before a SARA AM
static int has_last, after_am;                          // may a mark still join them?
static int scrolled;                                    // how many rows have left the screen

static int consonant(u32 c) { return c >= 0x0E01 && c <= 0x0E2E; }
static int upper_vowel(u32 c) { return c == 0x0E31 || (c >= 0x0E34 && c <= 0x0E37) || c == 0x0E47 || c == 0x0E4D || c == 0x0E4E; }
static int lower_vowel(u32 c) { return c >= 0x0E38 && c <= 0x0E3A; }
static int tone_mark(u32 c) { return c >= 0x0E48 && c <= 0x0E4C; }

static u32 glyph_of(u32 c) {                            // where the code point is in thai_font
    if (c >= ' ' && c <= '~') return c - ' ';
    if (c >= 0x0E01 && c <= 0x0E3A) return THAI + c - 0x0E01;
    if (c >= 0x0E3F && c <= 0x0E5B) return THAI + c - 0x0E01;
    return UNKNOWN;
}
static void draw_cell(struct cell c, u32 x, u32 y) {
    u32 letter = glyph_of(c.letter), left = consonant(c.letter) ? thai_left[c.letter - 0x0E01] : 0;
    if (c.lower) {                                      // these four give up their foot for a vowel below
        if (c.letter == 0x0E0D) letter = THAI_FORMS + 0;
        if (c.letter == 0x0E10) letter = THAI_FORMS + 1;
        if (c.letter == 0x0E0E) letter = THAI_FORMS + 2;
        if (c.letter == 0x0E0F) letter = THAI_FORMS + 3;
    }
    for (u32 j = 0; j < CELL_H; j++) {
        u32 bits = thai_font[letter][j];
        if (c.upper) bits |= thai_font[glyph_of(c.upper)][j] >> left;          // >> moves to the left
        if (c.lower) bits |= thai_font[glyph_of(c.lower)][j];
        if (c.tone) {                                   // without a vowel under it a tone comes down
            u32 down = c.upper ? 0 : LOW_TONE;
            if (j >= down) bits |= thai_font[glyph_of(c.tone)][j - down] >> left;
        }
        for (u32 i = 0; i < CELL_W; i++)
            REG(base + (y * CELL_H + j) * pitch + (x * CELL_W + i) * 4) = bits >> i & 1 ? INK : GROUND;
    }
}
static void forget(void) { has_last = after_am = 0; }
static void thai_clear(void) { clear(); forget(); }

static void new_line(void) {
    column = 0; forget();
    if (++row < THAI_ROWS) return;
    u64 end = base + (THAI_ROWS - 1) * CELL_H * pitch;
    for (u64 a = base; a < end; a += 4) REG(a) = REG(a + CELL_H * pitch);  // every row moves up by one
    box(0, (THAI_ROWS - 1) * CELL_H, WIDTH, CELL_H, GROUND);
    row--; scrolled++;
}
static void new_cell(struct cell c) {
    if (column == THAI_COLUMNS) new_line();             // the edge: go on in the next row
    draw_cell(c, column++, row);
    last = c; has_last = 1; after_am = 0;
}
static int join(u32 c) {                                // a mark joins the letter before it: no step to the right
    if (after_am && tone_mark(c) && !before_am.tone) {  // typed after SARA AM, it still belongs to the consonant
        before_am.tone = c; draw_cell(before_am, column - 2, row); return 1;
    }
    if (!has_last || !consonant(last.letter)) return 0;
    if (upper_vowel(c) && !last.upper && !last.lower) last.upper = c;
    else if (lower_vowel(c) && !last.upper && !last.lower) last.lower = c;
    else if (tone_mark(c) && !last.tone) last.tone = c;
    else return 0;
    draw_cell(last, column - 1, row); return 1;
}
static void sara_am(void) {                             // one code point, two places: a ring on the consonant, then SARA AA
    if (!has_last || !consonant(last.letter) || last.upper || last.lower) { new_cell((struct cell){ 0x0E33 }); return; }
    struct cell c = last; c.upper = 0x0E4D;
    if (column == THAI_COLUMNS) {                       // the consonant goes to the next row with its vowel
        draw_cell((struct cell){ ' ' }, column - 1, row); new_line(); column = 1;
    }
    draw_cell(c, column - 1, row);
    new_cell((struct cell){ 0x0E32 }); before_am = c; after_am = 1;
}
static void thai_put(u32 c) {
    if (c == '\n') { new_line(); return; }
    if (c < ' ' || c == 127 || (c >= 0x200B && c <= 0x200D) || c == 0xFEFF) return;    // no width, nothing to see
    if (c == 0x0E33) { sara_am(); return; }
    if (upper_vowel(c) || lower_vowel(c) || tone_mark(c)) {
        if (join(c)) return;
        struct cell alone = { ' ' };                    // no consonant for it: show it in a cell of its own
        if (upper_vowel(c)) alone.upper = c; else if (lower_vowel(c)) alone.lower = c; else alone.tone = c;
        new_cell(alone); return;
    }
    new_cell((struct cell){ c });
}
static void thai_print(const char *s) {                 // UTF-8
    struct utf8 u = { 0 };
    while (*s) utf8_byte(&u, *s++, thai_put);
    utf8_end(&u, thai_put);
}
