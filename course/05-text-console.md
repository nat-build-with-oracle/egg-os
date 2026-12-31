# บทที่ 5 Text console

Loop 1 Make it work · [← 4 Framebuffer](04-framebuffer.md) · [สารบัญ](README.md) · [6 Keyboard →](06-keyboard.md)

[![บทที่ 5 Text console ทั้งบทในภาพเดียว](pictures/05-text-console-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/05-text-console.png)

<sub>กดที่ภาพเพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>

[![บทที่ 5 Text console: Overview และผัง](pictures/05-text-console-1-overview.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/05-text-console.png)

[![บทที่ 5 Text console: โค้ดจริงของแต่ละหัวข้อ](pictures/05-text-console-2-code.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/05-text-console.png)

## Overview

ตัวอักษรบนจอคือ bitmap ที่ kernel วาดลง framebuffer ทีละ pixel

- **5.1 Glyph**: bitmap 8 x 8 เก็บใน 8 byte
- **5.2 draw_char**: แปลงแต่ละ bit เป็น pixel
- **5.3 Cursor**: ตำแหน่งตัวอักษรถัดไป และการขึ้นบรรทัดใหม่
- **5.4 Scroll**: เลื่อนทุกแถวขึ้นเมื่อเต็มจอ

## Technical

```
             'H'                  5.1 Glyph
              │                       1 byte = 1 แถว
              ▼                       bit 0 = pixel ซ้ายสุด
    0x33  ##..##..
    0x33  ##..##..
    0x33  ##..##..
    0x3F  ######..
    0x33  ##..##..
    0x33  ##..##..
    0x33  ##..##..
    0x00  ........
              │
              ▼
          draw_char               5.2 draw_char
              │                       ตรวจทีละ bit จากซ้ายไปขวา
        ┌─────┴─────┐
        ▼           ▼
     bit = 1     bit = 0              1 = สีตัวอักษร, 0 = สีพื้นหลัง
        │           │
        └─────┬─────┘
              ▼
         column + 1               5.3 Cursor
              │                       640 / 8 = 80 ตัวอักษรต่อแถว
              │                       ครบแถว: column = 0, row + 1
              ▼
          row = 60                5.4 Scroll
              │                       480 / 8 = 60 แถว คือเต็มจอ
              ▼
         rows up 1                    copy แถว 1-59 ไปที่แถว 0-58
                                      แล้วล้างแถว 59
```

## Code

### 5.1 Glyph

[programs/font.h:3](../programs/font.h#L3)

```c
static const u8 font[95][8] = {
…
{ 0x33, 0x33, 0x33, 0x3F, 0x33, 0x33, 0x33, 0x00 },   // H
```

95 ตัวอักษร ตัวละ 8 byte 1 byte คือ 1 แถว bit 0 คือ pixel ซ้ายสุด: `0x33` คือ 2 เส้นตั้งของ H และ `0x3F` คือเส้นขวาง

### 5.2 draw_char

[programs/screen.h:34](../programs/screen.h#L34)

```c
const u8 *glyph = font[c - ' '];
for (u32 y = 0; y < 8; y++)
    for (u32 x = 0; x < 8; x++)
        REG(base + (row * 8 + y) * pitch
            + (column * 8 + x) * 4)
            = glyph[y] >> x & 1 ? INK : GROUND;
```

`glyph[y] >> x & 1` คือ bit ของ pixel นั้น: 1 เขียนสีตัวอักษร `INK` 0 เขียนสีพื้น `GROUND` ครบ 64 pixel ได้ 1 ตัวอักษร

### 5.3 Cursor

[programs/screen.h:46](../programs/screen.h#L46)

```c
if (c == '\n' || column == COLUMNS) { column = 0; row++; }
…
if (c >= ' ' && c <= '~') draw_char(c, column++, row);
```

`column` กับ `row` คือตำแหน่ง cursor วาดแล้ว `column++` เจอ '\n' หรือครบ 80 ตัวอักษร จึงไป column 0 ของแถวถัดไป

### 5.4 Scroll

[programs/screen.h:40](../programs/screen.h#L40)

```c
u64 end = base + (HEIGHT - 8) * pitch;
for (u64 a = base; a < end; a += 4)
    REG(a) = REG(a + 8 * pitch);
box(0, HEIGHT - 8, WIDTH, 8, GROUND);
```

`8 * pitch` คือจำนวน byte ของตัวอักษร 1 แถว ทุก pixel ถูก copy ขึ้นไป 1 แถว แล้ว `box` ล้างแถวล่างสุด

## รันดู

```
just prove 5          # build แล้วทดสอบในเครื่องจำลอง
just screen 5       # เปิดจอเป็นหน้าต่าง พิมพ์ใน Terminal
```

## To do

- [ ] แสดงชื่อตัวเองบนจอ
- [ ] พิมพ์ 100 บรรทัดแล้วจอ scroll ถูกต้อง

---

[← 4 Framebuffer](04-framebuffer.md) · [สารบัญ](README.md) · [6 Keyboard →](06-keyboard.md)

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) แก้ที่นั่นครับ</sub>
