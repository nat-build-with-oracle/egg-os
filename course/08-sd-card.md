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

## Code

### 8.1 Initialize

[programs/sd.h:27](../programs/sd.h#L27)

```c
command(0x00000000, 0);
volt = command(0x08020000, 0x1AA);
do {
    command(0x37020000, 0);
    r = command(0x29020000, 0x40FF8000);
} while (!(r >> 31));
…
r = command(0x03020000, 0) & 0xFFFF0000;
command(0x07030000, r);
```

byte บนสุดคือหมายเลข command: `0x08020000` คือ CMD8 `0x29020000` คือ ACMD41 วนจน bit 31 ของคำตอบเป็น 1 คือ card พร้อม แล้ว CMD3 ให้ RCA และ CMD7 เลือก card

### 8.2 Read block

[programs/sd.h:43](../programs/sd.h#L43)

```c
BLOCKS = 1 << 16 | 512;
command(0x11220010, block * unit);
while (!(INTERRUPT & 0x20)) {}
for (int i = 0; i < 128; i++) w[i] = DATA;
```

`0x11220010` คือ CMD17 argument คือ block ที่ต้องการ รอจน controller แจ้งว่าข้อมูลมาแล้ว (`0x20`) แล้วอ่าน `DATA` 128 ครั้ง ครั้งละ 4 byte

### 8.3 Write block

[programs/sd.h:52](../programs/sd.h#L52)

```c
command(0x18220000, block * unit);
while (!(INTERRUPT & 0x10)) {}
for (int i = 0; i < 128; i++) DATA = w[i];
while (!(INTERRUPT & 2)) {}
```

`0x18220000` คือ CMD24 ข้อมูลไปทางตรงข้าม: CPU เขียน `DATA` 128 ครั้ง แล้วรอ `INTERRUPT & 2` คือ card เก็บข้อมูลเสร็จแล้ว

## รันดู

```
just prove 8          # build แล้วทดสอบในเครื่องจำลอง
just run 8          # เห็นผลใน Terminal หยุดด้วย Ctrl-A แล้ว X
```

## To do

- [ ] อ่าน block 0 แล้วแสดงเป็น hex บนจอ

---

[← 7 Shell](07-shell.md) · [สารบัญ](README.md) · [9 FAT32 →](09-fat32.md)

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) แก้ที่นั่นครับ</sub>
