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

## บทเรียน

เปิดไฟล์เหล่านี้ใน `programs/` ไว้ข้าง ๆ: `font.h`, `screen.h`, `05-console.c`

### ไม่มี font ให้ใช้

framebuffer รู้จักแต่สีของแต่ละจุด ถ้าอยากเห็นตัว A เราต้องรู้เองว่าจุดไหนสว่าง ภาพของตัวอักษรหนึ่งตัวเรียกว่า glyph ใน `font.h` แต่ละตัวมี 8 x 8 จุด เก็บใน 8 byte หนึ่ง byte คือหนึ่งแถว หนึ่ง bit คือหนึ่งจุด

ตัว A คือ `0C 1E 33 33 3F 33 33 00`

```
0C   . . # # . . . .
1E   . # # # # . . .
33   # # . . # # . .
33   # # . . # # . .
3F   # # # # # # . .
33   # # . . # # . .
33   # # . . # # . .
00   . . . . . . . .
```

ใน font นี้ bit 0 คือจุดซ้ายสุด ภาพจึงกลับด้านกับการเขียนเลขฐานสองบนกระดาษ ซึ่ง bit 0 อยู่ขวาสุด เช่นแถว 0x1E เขียนบนกระดาษคือ `00011110` บนจอคือ `. # # # # . . .`

### draw_char

ตารางเริ่มที่ตัวเว้นวรรค ตำแหน่งในตารางจึงเป็น `c - ' '` จากนั้นวน 8 แถว แถวละ 8 จุด `glyph[y] >> x & 1` หยิบทีละ bit ถ้าเป็น 1 เขียนสีตัวอักษร ถ้าเป็น 0 เขียนสีพื้น การเขียนสีพื้นด้วยทำให้ตัวใหม่ลบตัวเก่าในช่องเดียวกันไปเลย

โปรแกรมของบทนี้เริ่มบนบอร์ดจริงแล้ว (on the real board) โดยโหลดผ่านสาย LAN เมื่อวันที่ 31 ธันวาคม 2026 แต่ไม่ได้บันทึกภาพจอ ผลอื่นในบทนี้มาจากเครื่องจำลอง

### Cursor

จอ 640 x 480 แบ่งเป็น 80 คอลัมน์ 60 แถว `column` กับ `row` จำว่าตัวถัดไปอยู่ที่ไหน นอกจากวาดตัวอักษรธรรมดา `print_char` มีกรณีพิเศษเหล่านี้

- `\n` ไปต้นแถวถัดไป
- เต็ม 80 คอลัมน์แล้ว ขึ้นแถวใหม่เอง
- `\b` ถอยหนึ่งช่องแล้ววาดเว้นวรรคทับ ถ้าอยู่ต้นแถวจะกลับไปท้ายแถวบน ใช้กับปุ่ม backspace ของบทที่ 6 และ 7
- เลยแถวสุดท้าย เรียก `scroll`
- byte ที่อยู่นอกช่วงตั้งแต่เว้นวรรคถึง `~` ไม่ถูกวาด

### Scroll

เมื่อเลยแถวที่ 60 ไม่มีที่ให้เขียนแล้ว `scroll` copy ทุกจุดขึ้นไป 8 แถวของ pixel แล้วล้างแถวล่างสุด ครั้งหนึ่งต้องอ่านและเขียน 640 x 472 = 302,080 จุด จึงเป็นงานที่ช้าที่สุดของจอนี้

ข้อความที่เลื่อนพ้นขอบบนหายไปเลย เพราะเราไม่ได้เก็บตัวอักษรไว้ที่อื่น มีแต่จุดสีบนจอ

### ลองแก้ดู

ใน `programs/screen.h` หยิบ bit จากอีกฝั่ง

```diff
-            REG(base + (row * 8 + y) * pitch + (column * 8 + x) * 4) = glyph[y] >> x & 1 ? INK : GROUND;
+            REG(base + (row * 8 + y) * pitch + (column * 8 + x) * 4) = glyph[y] >> (7 - x) & 1 ? INK : GROUND;
```

`just screen 5` จะเห็นทุกตัวอักษรกลับซ้ายขวา และ `just prove 5` อ่านจอไม่ออก ได้เป็น `???? ??` ในเครื่องจำลอง เพราะ prove เทียบจุดบนจอกับ font ทีละตัว

### คำถาม

<details><summary>ทำไมโปรแกรมนี้แสดงภาษาไทยไม่ได้?</summary>

`font.h` มีแค่ 95 ตัวของ ASCII (รหัสของตัวอักษรภาษาอังกฤษ ตัวเลข และเครื่องหมาย) `print_char` วาดหนึ่ง byte ต่อหนึ่งช่อง และข้าม byte ที่อยู่นอกชุดนี้ ภาษาไทยใน UTF-8 ใช้ 3 byte ต่อตัว และสระกับวรรณยุกต์ต้องวาดซ้อนในช่องเดียวกับพยัญชนะ `05-thai.c` ทำทั้งสองอย่างนี้ ดูได้ด้วย `just screen 05-thai`

</details>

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

[programs/screen.h:47](../programs/screen.h#L47)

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

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) และ [course/lessons](https://github.com/nat-build-with-oracle/egg-os/tree/main/course/lessons) แก้ที่นั่นครับ</sub>
