# บทที่ 8 SD card

Loop 2 File system · [← 7 Shell](07-shell.md) · [สารบัญ](README.md) · [9 FAT32 →](09-fat32.md)

[![บทที่ 8 SD card ทั้งบทในภาพเดียว](pictures/08-sd-card-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/08-sd-card.png)

<sub>กดที่ภาพเพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>

[![บทที่ 8 SD card: Overview และผัง](pictures/08-sd-card-1-overview.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/08-sd-card.png)

[![บทที่ 8 SD card: โค้ดจริงของแต่ละหัวข้อ](pictures/08-sd-card-2-code.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/08-sd-card.png)

## Overview

SD card อ่านและเขียนเป็น block ขนาด 512 byte

- **8.1 Initialize**: CMD0, CMD8, ACMD41 และการเลือก card
- **8.2 Read block**: CMD17
- **8.3 Write block**: CMD24

## Technical

```
         GPIO 48-53               8.1 Initialize
              │                       ALT3 = EMMC controller
              ▼                       ที่ 0x3F300000
            CMD0                      reset card
              │
              ▼
            CMD8                      ตรวจแรงดันที่ card รองรับ
              │
  ┌──────────►│
  │           ▼
  │        ACMD41                     ถาม card ว่าพร้อมหรือยัง
  │           │
  └── 0 ─── ready
              │ 1
              ▼
      CMD2, CMD3, CMD7                อ่าน ID, รับหมายเลข RCA, เลือก card
              │
        ┌─────┴─────┐
        ▼           ▼
      CMD17       CMD24           8.2 Read block
        │           │             8.3 Write block
        ▼           ▼                 argument = หมายเลข block
       read       write               1 block = 512 byte
       DATA       DATA                128 ครั้ง ครั้งละ 4 byte
```

## บทเรียน

เปิดไฟล์เหล่านี้ใน `programs/` ไว้ข้าง ๆ: `sd.h`, `08-sdcard.c`

### เก็บข้อมูลไว้หลังปิดเครื่อง

RAM หายเมื่อไม่มีไฟ SD card ไม่หาย แต่อ่านทีละ byte ไม่ได้ ต้องอ่านและเขียนครั้งละ 1 block คือ 512 byte block 0 อยู่หน้าสุด

เราคุยกับการ์ดผ่าน EMMC controller เขียน argument ลง `ARGUMENT` และหมายเลขคำสั่งลง `COMMAND` แล้วรอ bit ใน `INTERRUPT` บอกว่าเสร็จ (เป็นแค่ register สถานะ เรายังวนอ่านเอง ส่วน interrupt จริงอยู่บทที่ 14) controller คือวงจรใน chip ที่คุยกับอุปกรณ์แทน CPU จากนั้นอ่านคำตอบจาก `RESPONSE`

EMMC controller คือวงจรใน chip ที่คุยกับการ์ดแบบ SD ได้ ค่าที่เขียนลง `COMMAND` ไม่ได้มีแค่หมายเลขคำสั่ง เช่น `0x11220010` ของ CMD17 แยกได้ดังนี้

| bit | ในตัวอย่าง | บอก controller ว่า |
|---|---|---|
| 29 ถึง 24 | 0x11 = 17 | หมายเลขคำสั่ง |
| 21 | 1 | มีข้อมูลตามมา |
| 17 ถึง 16 | 10 | คำตอบยาว 48 bit (01 = 136 bit, 11 = 48 bit และการ์ดอาจไม่ว่างต่อ) |
| 4 | 1 | ข้อมูลมาจากการ์ด (0 = ส่งไปที่การ์ด) |

### ปลุกการ์ด

การ์ดรับคำสั่งอ่านไม่ได้ทันที ต้องทำตามลำดับ

1. **CMD0** reset การ์ด
2. **CMD8** ส่ง 0x1AA ไป การ์ดที่เข้าใจจะตอบ 0x1AA กลับมา
3. **ACMD41** ถามว่าพร้อมหรือยัง ถามซ้ำจน bit 31 เป็น 1 ACMD ต้องมี CMD55 นำหน้าทุกครั้ง
4. **CMD2, CMD3** ขอชื่อและหมายเลขประจำการ์ด
5. **CMD7** เลือกการ์ดนี้
6. **CMD16** ตั้งขนาด block เป็น 512 byte

ช่วงนี้ใช้ clock ช้า เพราะการ์ดยังไม่พร้อมรับความเร็วสูง โค้ดของเราใช้ clock ช้าต่อไปตลอด จึงง่ายแต่ไม่เร็ว

คำตอบของ ACMD41 มี bit 30 บอกชนิดการ์ดด้วย การ์ดใหญ่นับเป็น block การ์ดเก่าขนาดไม่เกิน 2 GB นับเป็น byte ตัวแปร `unit` จึงเป็น 1 หรือ 512 ถ้าลืมข้อนี้ จะอ่านได้ถูกแค่ block 0 เพราะ 0 คูณอะไรก็ได้ 0

### อ่านและเขียน

CMD17 อ่าน 1 block: รอจนข้อมูลมา แล้วอ่าน `DATA` 128 ครั้ง ครั้งละ 4 byte CMD24 เขียน: รอจนมีที่ว่าง เขียน `DATA` 128 ครั้ง แล้ว**รอจนการ์ดเขียนเสร็จ** ถ้าไม่รอขั้นสุดท้าย คำสั่งถัดไปอาจมาถึงตอนที่การ์ดยังทำงานอยู่

### โปรแกรมทดสอบ

`08-sdcard.c` อ่าน block 0 แล้วดู 2 byte สุดท้าย ต้องเป็น 55 AA จากนั้นเขียนลง block 9 ล้าง buffer แล้วอ่านกลับมาเทียบ block 9 อยู่ระหว่างตาราง partition กับ partition แรก ในการ์ดที่เราสร้างไม่มีใครใช้ บนการ์ดจริง โปรแกรมนี้เขียนทับ block 9 การ์ดแบบ GPT เก็บตาราง partition ไว้ที่ block นี้ จึงใช้การ์ดทดลองที่ไม่มีข้อมูลสำคัญเท่านั้น โปรแกรมนี้ยังไม่เคยคุยกับการ์ดจริง ผลในบทนี้มาจากเครื่องจำลอง การล้าง buffer จำเป็นมาก ถ้าไม่ล้าง การอ่านที่ไม่ทำอะไรเลยก็จะดูเหมือนถูก

### ลองแก้ดู

ใน `programs/08-sdcard.c` อ่านกลับจากคนละ block

```diff
-    sd_read(9, b);
+    sd_read(10, b);
```

`just prove 8` ได้ `block 9 wrong 1fe` ในเครื่องจำลอง คือผิด 510 จาก 512 byte block 10 เป็น 0 ทั้งหมด ส่วนค่าที่เราเขียนคือ `i * 7` ซึ่งเป็น 0 แค่สองตำแหน่ง คือ i = 0 และ 256 สองตำแหน่งนี้ตรงกันโดยบังเอิญ

### คำถาม

<details><summary>อยากเปลี่ยน 1 byte กลาง block ต้องทำอย่างไร?</summary>

อ่านทั้ง block เข้า RAM แก้ byte นั้น แล้วเขียนกลับทั้ง block เป็น read-modify-write แบบเดียวกับ register ในบทที่ 2 บทที่ 10 ใช้วิธีนี้กับ directory

</details>

## Code

### 8.1 Initialize

[programs/sd.h:53](../programs/sd.h#L53)

```c
command(0x00000000, 0);
volt = command(0x08020000, 0x1AA);
do {
    command(0x37020000, 0);
    r = command(0x29020000, 0x40FF8000);
} while (!(r >> 31));
…
r = command(0x03020000, 0) & 0xFFFF0000;
rca = r; command(0x07030000, r);
```

byte บนสุดคือหมายเลข command: `0x08020000` คือ CMD8 `0x29020000` คือ ACMD41 วนจน bit 31 ของคำตอบเป็น 1 คือ card พร้อม แล้ว CMD3 ให้ RCA และ CMD7 เลือก card

### 8.2 Read block

[programs/sd.h:68](../programs/sd.h#L68)

```c
command(0x11220010, block * unit);
if (!comes(0x20)) return 0;
for (int i = 0; i < 128; i++) w[i] = DATA;
return comes(2);
```

`0x11220010` คือ CMD17 argument คือ block ที่ต้องการ `comes` รอ bit ที่บอก ไม่เกิน 1 วินาที และตอบ 0 ถ้าเกิด error `0x20` คือข้อมูลมาแล้ว จากนั้นอ่าน `DATA` 128 ครั้ง ครั้งละ 4 byte `comes(2)` คือรับครบและ checksum ถูก

### 8.3 Write block

[programs/sd.h:75](../programs/sd.h#L75)

```c
command(0x18220000, block * unit);
if (!comes(0x10)) return 0;
for (int i = 0; i < 128; i++) DATA = w[i];
if (!comes(2)) return 0;
```

`0x18220000` คือ CMD24 ข้อมูลไปทางตรงข้าม: CPU เขียน `DATA` 128 ครั้ง แล้วรอ `comes(2)` คือ card ไม่ยุ่งแล้ว จากนั้นโค้ดถามสถานะด้วย CMD13 ว่าเก็บได้จริงไหม

## รันดู

```
just prove 8          # build แล้วทดสอบในเครื่องจำลอง
just run 8          # เห็นผลใน Terminal หยุดด้วย Ctrl-A แล้ว X
```

## To do

- [ ] อ่าน block 0 แล้วแสดงเป็น hex บนจอ

---

[← 7 Shell](07-shell.md) · [สารบัญ](README.md) · [9 FAT32 →](09-fat32.md)

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) และ [course/lessons](https://github.com/nat-build-with-oracle/egg-os/tree/main/course/lessons) แก้ที่นั่นครับ</sub>
