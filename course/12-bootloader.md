# บทที่ 12 Bootloader

Loop 3 Bootloader · [← 11 Boot sequence](11-boot-sequence.md) · [สารบัญ](README.md) · [13 Boot menu →](13-boot-menu.md)

[![บทที่ 12 Bootloader ทั้งบทในภาพเดียว](pictures/12-bootloader-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/12-bootloader.png)

<sub>กดที่ภาพเพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>

[![บทที่ 12 Bootloader: Overview และผัง](pictures/12-bootloader-1-overview.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/12-bootloader.png)

[![บทที่ 12 Bootloader: โค้ดจริงของแต่ละหัวข้อ](pictures/12-bootloader-2-code.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/12-bootloader.png)

## Overview

Bootloader คือโปรแกรมที่อ่าน kernel จากไฟล์ ตรวจความถูกต้อง แล้ว jump ไป

- **12.1 Relocation**: ย้าย bootloader ออกจาก 0x80000
- **12.2 Load**: อ่าน kernel จาก FAT32 ของ Loop 2
- **12.3 Check**: ตรวจขนาดและ checksum
- **12.4 Jump**: จัดการ cache แล้ว branch ไปที่ kernel

## Technical

```
     ┌─────────────────┐
     │ 0x80000         │          12.1 Relocation
     │ bootloader      │              kernel ต้องใช้ address นี้
     └────────┬────────┘              bootloader จึง copy ตัวเอง
              ▼
     ┌─────────────────┐
     │ 0x1000000       │              แล้ว jump ไปทำงานต่อที่นี่
     │ bootloader copy │
     └────────┬────────┘
              ▼
        read kernel               12.2 Load
              │                       อ่านไฟล์จาก FAT32 (Loop 2)
              │                       เขียนลงที่ 0x80000
              ▼
          checksum                12.3 Check
              │                       เทียบกับค่าที่มากับไฟล์
        ┌─────┴─────┐
        ▼           ▼
      same        wrong               wrong: แสดง error ไม่ jump
        │
        └─────┐
              ▼
          ic iallu                12.4 Jump
              │                       ล้าง instruction cache
              ▼
            br x1                     x1 = 0x80000, kernel เริ่มทำงาน
```

## Code

### 12.1 Relocation

[programs/12-bootloader.S:15](../programs/12-bootloader.S#L15)

```asm
adr  x0, _start
mov  x1, #0x1000000
adr  x2, end
copy
…
add  x1, x1, x4
br   x1
```

`copy` ย้ายทั้งโปรแกรมจาก 0x80000 ไป `#0x1000000` ทีละ 8 byte แล้ว `br` ไปที่คำสั่งถัดไปในสำเนาใหม่ จากนั้น 0x80000 จึงว่างให้ kernel

### 12.2 Load

[programs/boot.h:12](../programs/boot.h#L12)

```c
struct entry *e = find(name);
if (!e) return "not on the card";
u32 size = e->size;
if (size < 8 || size > HOME - KERNEL - 0x10000)
    return "wrong size";
file_read(e, (void *)KERNEL);
```

ตรวจขนาดก่อนอ่าน: ไฟล์ต้องไม่ยาวจนทับ bootloader ที่ `HOME` แล้ว `file_read` จาก Loop 2 เขียนไฟล์ลงที่ `KERNEL` คือ 0x80000 โดยตรง

### 12.3 Check

[programs/boot.h:17](../programs/boot.h#L17)

```c
size -= 4;
if (crc32((u8 *)KERNEL, size) != four((u8 *)KERNEL + size))
    return "wrong sum";
```

4 byte ท้ายไฟล์คือ CRC-32 ที่คำนวณมาจากคอมพิวเตอร์ `crc32` คำนวณใหม่จากข้อมูลใน RAM ผิดแม้ 1 bit ค่าก็ไม่ตรง จึง return `"wrong sum"` และไม่ jump

### 12.4 Jump

[programs/boot.h:23](../programs/boot.h#L23)

```c
"dsb sy\n ic iallu\n"
"dsb sy\n isb\n"
"br %0" :: "r"(KERNEL));
```

`dsb sy` รอให้การเขียน RAM เสร็จ `ic iallu` ล้าง instruction cache CPU จึงไม่รันคำสั่งเก่าของ address เดิม แล้ว `br` ไปที่ 0x80000

## รันดู

```
just prove 12          # build แล้วทดสอบในเครื่องจำลอง
just run 12         # เห็นผลใน Terminal หยุดด้วย Ctrl-A แล้ว X
```

## To do

- [ ] เปลี่ยน kernel โดย copy ไฟล์ใหม่ลง SD card

---

[← 11 Boot sequence](11-boot-sequence.md) · [สารบัญ](README.md) · [13 Boot menu →](13-boot-menu.md)

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) แก้ที่นั่นครับ</sub>
