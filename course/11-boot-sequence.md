# บทที่ 11 Boot sequence

Loop 3 Bootloader · [← 10 File command](10-file-command.md) · [สารบัญ](README.md) · [12 Bootloader →](12-bootloader.md)

[![บทที่ 11 Boot sequence ทั้งบทในภาพเดียว](pictures/11-boot-sequence-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/11-boot-sequence.png)

<sub>กดที่ภาพเพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>

[![บทที่ 11 Boot sequence: Overview และผัง](pictures/11-boot-sequence-1-overview.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/11-boot-sequence.png)

[![บทที่ 11 Boot sequence: โค้ดจริงของแต่ละหัวข้อ](pictures/11-boot-sequence-2-code.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/11-boot-sequence.png)

## Overview

ศึกษาทุกโปรแกรมที่รันก่อน kernel ตั้งแต่เปิดเครื่อง

- **11.1 Boot ROM**: โปรแกรมใน chip อ่าน bootcode.bin
- **11.2 start.elf**: อ่าน config.txt แล้วโหลด kernel
- **11.3 Exception level**: ระดับสิทธิ์ของ CPU ตอนเริ่ม kernel

## Technical

```
          power on
              │
              ▼
          boot ROM                11.1 Boot ROM
              │                       อยู่ใน chip แก้ไขไม่ได้
              │                       รันบน GPU, ARM ยังไม่ทำงาน
              ▼
        bootcode.bin                  รันใน cache 128 KB แล้วเปิดใช้ RAM
              │
              ▼
          start.elf               11.2 start.elf
              │                       อ่าน config.txt:
              │                       arm_64bit=1
              │                       kernel=kernel8.img
              │                       kernel_address=0x80000
              ▼
           armstub                    โปรแกรมแรกบน ARM เริ่มที่ EL3
              │                       ลงมาที่ EL2, core 1-3 รอ
              ▼
           _start                 11.3 Exception level
              │                       EL3 firmware, EL2 hypervisor
              │                       EL1 kernel, EL0 user program
              ▼
       CurrentEL = EL2                kernel ของเราเริ่มที่ EL2
```

## บทเรียน

ไฟล์ที่ควรเปิดข้างบทนี้ อยู่ใน `programs/` คือ `start.S`, `11-level.c`, `link.ld`, `pi.h`, `config.txt`

### ก่อนคำสั่งแรกของเรา

บทที่ 1 เริ่มที่ 0x80000 บทนี้ย้อนไปดูว่าใครพาเรามาถึงตรงนั้น บน Raspberry Pi 3 ไม่ใช่ ARM CPU แต่เป็น GPU (หน่วยประมวลผลภาพใน chip เดียวกัน) ที่เริ่มทำงานก่อน

1. **Boot ROM** โปรแกรมที่ฝังใน chip ตั้งแต่โรงงาน แก้ไม่ได้ อ่าน `bootcode.bin` จาก partition FAT บน SD card
2. **bootcode.bin** เปิด RAM แล้วโหลด `start.elf` ก่อนหน้านี้ RAM ยังใช้ไม่ได้
3. **start.elf** คือ firmware อ่าน `config.txt` วาง kernel ลง RAM แล้วปล่อย ARM CPU ซึ่งรันโปรแกรมสั้น ๆ ของ firmware (armstub) ก่อน แล้วจึงมาถึง kernel ของเรา
4. **armstub** เริ่มที่ EL3 ตั้งค่าพื้นฐานของ CPU แล้วลงมา EL2 core 0 ไปที่ kernel ส่วน core 1 ถึง 3 รออยู่

ลำดับนี้อธิบายว่าทำไม partition แรกของ SD card ต้องเป็น FAT: Boot ROM ต้องหา `bootcode.bin` ให้เจอเอง และทำไมไฟล์ของ Raspberry Pi Ltd. 3 ไฟล์ (`bootcode.bin`, `start.elf` และ `fixup.dat` ที่ใช้คู่กับ `start.elf`) ต้องอยู่บนการ์ดของเราด้วย แม้ OS จะเขียนเองทั้งหมด

โค้ดของ Boot ROM ไม่มีให้อ่าน หัวข้อ 11.1 ใน Code จึงเป็นรายชื่อไฟล์ที่ `just card` ใส่ลงโฟลเดอร์สำหรับการ์ด

ใน QEMU ไม่มีขั้นเหล่านี้ QEMU วาง kernel ที่ 0x80000 เอง และไม่อ่าน `config.txt` ส่วนนี้จึงทดสอบได้บนบอร์ดจริงเท่านั้น

### Exception level

CPU มีระดับสิทธิ์ 4 ระดับ EL3 สูงสุด EL0 ต่ำสุด โปรแกรมทั่วไปรันที่ EL0, kernel ที่ EL1, hypervisor ที่ EL2 kernel ของเราเริ่มที่ EL2 ค่าอยู่ใน register `CurrentEL` ที่ bit 2 และ 3 จึงต้องเลื่อนขวา 2 ก่อนพิมพ์ บทที่ 14 ลงไปที่ EL1

### ตรวจเองว่าเริ่มถูก

`11-level.c` พิมพ์สามค่า: ระดับ, address จริงของ `_start`, และตัวแปร `nothing` ที่ไม่ได้กำหนดค่า `adr` คำนวณจากตำแหน่งที่คำสั่งรันอยู่ จึงบอก address จริง linker กำหนดเลข address ของทุกชื่อไว้ตั้งแต่ตอน build ตาม `link.ld` ถ้าใช้เลขนั้นตรง ๆ จะได้ 0x80000 เสมอ แม้โปรแกรมถูกวางไว้ที่อื่น ส่วน `adr` บวกระยะจากคำสั่งที่กำลังรัน ถ้า firmware วาง kernel ผิดที่ จะเห็นทันที

ก่อนรัน `prove` ใส่ 0xDEADBEEF ไว้ในตำแหน่งของ `nothing` เพราะ RAM ใน QEMU เริ่มเป็น 0 อยู่แล้ว ถ้าไม่ใส่ขยะไว้ก่อน จะไม่รู้เลยว่า `start.S` ล้าง .bss จริงหรือไม่

### ลองแก้ดู

ใน `programs/start.S` ข้ามการล้าง .bss

```diff
-    b.hs ready
+    b    ready
```

`just prove 11` แสดง `bss deadbeef` (ในเครื่องจำลอง) ตัวแปรที่ภาษา C สัญญาว่าเป็น 0 กลับไม่เป็น 0 บรรทัดนั้นขึ้นต้นด้วย `WRONG` เพราะไม่ตรงกับผลปกติ ซึ่งเป็นสิ่งที่การทดลองนี้ต้องการให้เห็น ความผิดนี้หาเจอยากบนบอร์ดจริง เพราะบางครั้ง RAM เป็น 0 พอดี โปรแกรมจึงถูกเป็นบางครั้ง ใส่คำสั่งเดิมกลับก่อนไปต่อ ทุกบทที่ใช้ภาษา C ใช้ไฟล์นี้

### คำถาม

<details><summary>เปลี่ยน start.elf เป็นของเราเองได้ไหม?</summary>

ในหลักสูตรนี้ไม่ได้ทำ `start.elf` เป็นโปรแกรมของ GPU ไม่ใช่ของ ARM และเป็นของ Raspberry Pi Ltd. ที่ไม่ได้เปิด source เราจึงเริ่มเขียนเองจากจุดที่ ARM CPU เริ่มทำงาน

</details>

## Code

### 11.1 Boot ROM

[programs/pi.py:701](../programs/pi.py#L701)

```python
FIRMWARE = ["bootcode.bin", "start.elf", "fixup.dat",
            "LICENCE.broadcom"]
```

boot ROM แก้ไขไม่ได้ เรากำหนดได้แค่ไฟล์ที่มันหา: `bootcode.bin` ใน partition แรกที่เป็น FAT32 แล้ว bootcode.bin หา `start.elf` ต่อ คำสั่ง just card นำไฟล์เหล่านี้จาก Raspberry Pi มาใส่ให้

### 11.2 start.elf

[programs/config.txt:2](../programs/config.txt#L2)

```
arm_64bit=1
kernel=kernel8.img
kernel_address=0x80000
```

start.elf อ่านไฟล์นี้: `arm_64bit=1` เริ่ม ARM แบบ 64 bit โหลด `kernel8.img` ไปที่ `0x80000` ถ้าไม่มีบรรทัดสุดท้าย firmware วาง kernel 64 bit ที่ 0x200000

### 11.3 Exception level

[programs/11-level.c:7](../programs/11-level.c#L7)

```c
__asm__("mrs %0, CurrentEL" : "=r"(level));
__asm__("adr %0, _start" : "=r"(first));
…
say("EL"); hex(level >> 2, 1);
```

`CurrentEL` เก็บระดับไว้ที่ bit 2-3 จึงเลื่อนขวา 2 ตำแหน่ง `adr` ให้ address ที่โปรแกรมอยู่จริง ในเครื่องจำลองได้ EL2 และ 0x80000

## รันดู

```
just prove 11          # build แล้วทดสอบในเครื่องจำลอง
just run 11         # เห็นผลใน Terminal หยุดด้วย Ctrl-A แล้ว X
```

## To do

- [ ] print ค่า CurrentEL และ address ของ _start บนบอร์ดจริง

---

[← 10 File command](10-file-command.md) · [สารบัญ](README.md) · [12 Bootloader →](12-bootloader.md)

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) และ [course/lessons](https://github.com/nat-build-with-oracle/egg-os/tree/main/course/lessons) แก้ที่นั่นครับ</sub>
