# บทที่ 12 Bootloader

Loop 3 Bootloader · [← 11 Boot sequence](11-boot-sequence.md) · [สารบัญ](README.md) · [13 Boot menu →](13-boot-menu.md)

[![บทที่ 12 Bootloader ทั้งบทในภาพเดียว](pictures/12-bootloader-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/12-bootloader.png)

<sub>กดที่ภาพเพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>

[![บทที่ 12 Bootloader: Overview และผัง](pictures/12-bootloader-1-overview.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/12-bootloader.png)

[![บทที่ 12 Bootloader: โค้ดจริงของแต่ละหัวข้อ](pictures/12-bootloader-2-code.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/12-bootloader.png)

## Overview

Bootloader คือโปรแกรมที่วาง kernel ลง RAM ตรวจความถูกต้อง แล้ว jump ไป โปรแกรมของบทนี้พก kernel มาในตัว ส่วนการอ่านจาก SD card และตรวจ checksum อยู่ในโปรแกรมของบทที่ 13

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

## บทเรียน

ไฟล์ที่ควรเปิดข้างบทนี้ อยู่ใน `programs/` คือ `12-bootloader.S`, `03-uart.S`, `boot.h`

### โปรแกรมที่เริ่มโปรแกรมอื่น

ทุกครั้งที่แก้ kernel เราต้องเปลี่ยน `kernel8.img` ถ้าไฟล์นั้นเสีย บอร์ดก็ไม่ขึ้น bootloader คือโปรแกรมเล็กที่ firmware เริ่มแทน แล้วจึงเลือก อ่าน ตรวจ และเริ่ม kernel ตัวจริง

### สองโปรแกรมต้องการที่เดียวกัน

firmware วาง bootloader ที่ 0x80000 แต่ kernel ก็ link ไว้สำหรับ 0x80000 ถ้า bootloader วาง kernel ลงไปเลย มันจะเขียนทับคำสั่งที่ตัวเองกำลังรัน จึงต้องย้ายตัวเองออกก่อน ขั้นนี้เรียกว่า relocation

โปรแกรมของบทนี้ `12-bootloader.S` ไม่อ่าน SD card และไม่ตรวจ มันพก kernel `03-uart` มาในไฟล์ของตัวเอง ส่วนอ่านและตรวจอยู่ใน `boot.h` ซึ่งรันในบทที่ 13 ถ้าอยากเปลี่ยน kernel ในบทนี้ ให้แก้ข้อความใน `programs/03-uart.S` แล้ว `just run 12` ส่วน To do ที่ให้ copy ไฟล์ลงการ์ดเป็นงานต่อยอด ต้องใช้โค้ดของบทที่ 13

`12-bootloader.S` ทำ 5 ขั้น

1. copy ตัวเองจาก 0x80000 ไป 0x1000000
2. คำนวณว่า `moved` อยู่ตรงไหนในที่ใหม่ แล้ว `br` (กระโดดไป address ที่อยู่ใน register) ไปที่นั่น
3. copy kernel ที่ติดมาในไฟล์ (`.incbin`) ไป 0x80000
4. ล้าง instruction cache
5. `br` ไป 0x80000

### โค้ดที่รันได้ทุก address

หลังย้าย คำสั่งเดิมต้องทำงานถูกในที่ใหม่ `adr` คำนวณ address จากตำแหน่งของตัวมันเอง จึงถูกเสมอ ส่วน `ldr x0, =kernel` ใช้ค่าที่ linker เขียนไว้ตายตัว จะชี้กลับไปที่เก่า โปรแกรมนี้จึงหา address ของส่วนต่าง ๆ ในตัวเองด้วย `adr` เท่านั้น

บทที่ 13 ใช้อีกวิธี: link bootloader ไว้ที่ 0x1000000 ตั้งแต่แรก แล้วให้ `start.S` ส่วน `HOME` ย้ายก่อนเข้าภาษา C

### Cache

CPU จำคำสั่งที่เคยอ่านไว้ใน instruction cache เราเพิ่งเขียนคำสั่งใหม่ทับ address เดิม ถ้าไม่ล้าง CPU อาจรันคำสั่งเก่า `ic iallu` ล้างทั้งหมด `dsb` ครั้งแรกรอให้ kernel ที่ copy ถูกเขียนเสร็จ `dsb` ครั้งที่สองรอให้ `ic iallu` เสร็จ แล้ว `isb` ทิ้งคำสั่งที่ CPU อ่านล่วงหน้าไว้

### ตรวจก่อนเริ่ม

`load` ใน `boot.h` ซึ่งบทที่ 13 ใช้ อ่าน kernel จาก FAT32 แล้วตรวจสองอย่าง ขนาดต้องไม่ใหญ่จนทับ bootloader เอง และ 4 byte ท้ายไฟล์ต้องตรงกับ CRC-32 (ค่าตรวจสอบที่คำนวณจากทุก byte) ของส่วนที่เหลือ ไฟล์ที่ copy มาไม่ครบจึงไม่ถูกรัน CRC จับความเสียหายได้ แต่ไม่ได้บอกว่าใครเป็นคนทำไฟล์ เรื่องนั้นต้องใช้ลายเซ็นดิจิทัล

### ลองแก้ดู

ใน `programs/12-bootloader.S` ย้ายไปอีกที่หนึ่ง แก้ทั้งสองบรรทัด

```diff
-    mov  x1, #0x1000000
+    mov  x1, #0x2000000
```

`just run 12` ยังได้ `Hello` (ในเครื่องจำลอง) โค้ดรันได้ทุก address จึงไม่สนใจว่าย้ายไปที่ไหน (`just prove 12` จะบอกว่า WRONG เพราะมันไปดูที่ 0x1000000) ถ้าแก้แค่บรรทัดเดียวจะเป็นอย่างไร? ลองคิดก่อนรัน

ลองเสร็จแล้วใส่ `#0x1000000` กลับทั้งสองบรรทัด

### คำถาม

<details><summary>แก้แค่บรรทัดเดียวใน 2 บรรทัดข้างบน จะเกิดอะไร?</summary>

ไม่มีอะไรขึ้นเลย ทั้งสองแบบ (ลองในเครื่องจำลอง) เพราะ copy ไปที่หนึ่ง แต่ `br` ไปอีกที่ ซึ่งไม่มีโปรแกรมของเรา

</details>

<details><summary>ทำไมส่วนที่รันก่อนย้ายต้องไม่ copy ทับตัวเอง?</summary>

ปลายทางอยู่ห่างจากต้นทาง 0x1000000 ลบ 0x80000 คือเกือบ 16 MB ส่วนโปรแกรมรวม kernel ที่พกมายาว 296 byte จึงไม่ซ้อนกัน ถ้าย้ายไปใกล้มากจนช่วงซ้อนกัน การ copy จะเขียนทับคำสั่งที่ยังไม่ได้ copy

</details>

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

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) และ [course/lessons](https://github.com/nat-build-with-oracle/egg-os/tree/main/course/lessons) แก้ที่นั่นครับ</sub>
