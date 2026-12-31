# บทที่ 13 Boot menu

Loop 3 Bootloader · [← 12 Bootloader](12-bootloader.md) · [สารบัญ](README.md) · [14 Interrupt →](14-interrupt.md)

[![บทที่ 13 Boot menu ทั้งบทในภาพเดียว](pictures/13-boot-menu-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/13-boot-menu.png)

<sub>กดที่ภาพเพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>

[![บทที่ 13 Boot menu: Overview และผัง](pictures/13-boot-menu-1-overview.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/13-boot-menu.png)

[![บทที่ 13 Boot menu: โค้ดจริงของแต่ละหัวข้อ](pictures/13-boot-menu-2-code.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/13-boot-menu.png)

## Overview

เก็บ kernel ไว้มากกว่า 1 ตัว และกลับไปใช้ตัวเดิมเมื่อตัวใหม่ค้าง

- **13.1 Menu**: เลือก kernel ด้วย keyboard
- **13.2 Kernel A กับ B**: ตัวที่ใช้อยู่ กับตัวที่ทดลอง
- **13.3 Watchdog**: reset เมื่อ kernel ค้าง

## Technical

```
         bootloader
              │
  ┌──────────►│
  │           ▼
  │          menu                 13.1 Menu
  │           │                       เลือกด้วย keyboard
  │           │                       ไม่กดภายใน 3 วินาที: ใช้ A
  │      ┌────┴────┐
  │      ▼         ▼
  │  kernel A  kernel B           13.2 Kernel A กับ B
  │                │                  A = ใช้อยู่, B = ทดลอง
  │                │                  ก่อนรัน B จดลง SD card ว่ากำลังลอง
  │                ▼
  │            watchdog           13.3 Watchdog
  │                │                  ตั้งเวลาไว้ ไม่เกิน 15 วินาที
  │           ┌────┴────┐
  │           ▼         ▼
  │         hang      works           hang: ครบเวลา reset กลับไปใช้ A
  │           │         │
  └─ reset ───┘         ▼
                     A = B            works: ใช้ B เป็นตัวหลัก
```

## บทเรียน

ไฟล์ที่ควรเปิดข้างบทนี้ อยู่ใน `programs/` คือ `13-menu.c`, `13-works.c`, `boot.h`

### เปลี่ยน kernel โดยไม่กลัว

kernel ใหม่อาจค้างตั้งแต่เริ่ม ถ้ามีตัวเดียว ต้องถอดการ์ดมาแก้ เราจึงเก็บสองตัว: `KERNELA.IMG` ที่ใช้ได้แน่ กับ `KERNELB.IMG` ที่กำลังทดลอง

ทั้งสองไฟล์ต้องมี CRC-32 4 byte ต่อท้าย (byte ต่ำก่อน) ในเครื่องจำลอง `pi.py` สร้างให้ (ดู `summed` และ `card_for`) `prove` สร้างการ์ดใหม่ทุกครั้ง ส่วน `run` สร้างเมื่อยังไม่มี `programs/.work/13-menu.card` แล้วใช้ใบเดิม บนการ์ดของ `run` B คือ `01-kernel` ซึ่งค้างเสมอ สำหรับบอร์ดจริง `just card 13` ใส่ `KERNELA.IMG` (คือ `03-uart`) และ `KERNELB.IMG` (คือ `13-works`) ไว้ในโฟลเดอร์ให้ copy ลงการ์ด ยังไม่ได้ลองบทนี้บนบอร์ดจริง ถ้าจะใช้ kernel ของตัวเอง ต่อ CRC-32 ด้วยคำสั่งนี้

```
python3 -c 'import sys,zlib; d=open(sys.argv[1],"rb").read(); open(sys.argv[2],"wb").write(d+zlib.crc32(d).to_bytes(4,"little"))' my.img KERNELB.IMG
```

B ของเราต้องหยุด watchdog และเขียน `W` แบบ `13-works.c` ไม่เช่นนั้นจะถูก reset ใน 5 วินาที

### Menu

bootloader พิมพ์ `a or b?` แล้วรอ 3 วินาที ใช้ system timer ที่นับทีละไมโครวินาที (`micros`) ถ้าไม่มีใครพิมพ์ ใช้ตัวปกติ `| 32` เปลี่ยน A เป็น a จึงพิมพ์ตัวใหญ่ก็ได้

### Watchdog

CPU ที่ค้างช่วยตัวเองไม่ได้ จึงต้องใช้ hardware อีกตัว watchdog นับถอยหลัง ถึง 0 แล้ว reset ทั้ง chip bootloader ตั้งไว้ 5 วินาทีก่อนเริ่ม B ถ้า B ทำงานได้ B ต้องสั่งหยุด watchdog เอง ถ้า B ค้าง ไม่มีใครหยุด บอร์ดจึง reset

register ของ watchdog รับค่าเฉพาะเมื่อ byte บนเป็น 0x5A เพื่อกันการเขียนโดยไม่ตั้งใจ

- `PM + 0x24` (WDOG) เวลาที่เหลือ 1 วินาทีคือ 65536 จึงเลื่อน `seconds` ไป 16 bit
- `PM + 0x1C` (RSTC) เขียน 0x20 คือถึง 0 แล้ว reset ทั้ง chip เขียน 0x102 คือค่าปกติ ใช้ยกเลิก

register ชุดนี้ไม่อยู่ในเอกสาร BCM2835 ARM Peripherals เลขมาจาก driver `bcm2835_wdt` ของ Linux

### จำข้าม reset

หลัง reset bootloader เริ่มใหม่หมด RAM ใช้เก็บเรื่องนี้ไม่ได้ จึงจดหนึ่งตัวอักษรไว้ใน block 1 ของการ์ด (การ์ดที่ใช้ partition แบบ GPT เก็บข้อมูลสำคัญที่ block นี้ จึงใช้การ์ดแบบ MBR ที่ไม่มีข้อมูลสำคัญ)

- `T` กำลังลอง B เขียนก่อน jump
- `W` B ทำงานได้ B เป็นคนเขียนเอง
- 0 ไม่มีอะไรค้างอยู่

เปิดเครื่องแล้วเจอ `T` แปลว่าลอง B แล้วไม่มีใครมาเปลี่ยนเป็น `W` คือ B ไม่ขึ้น bootloader จึงบอก `b did not come up` แล้วกลับไปใช้ A ถ้าเจอ `W` ตัวปกติเปลี่ยนเป็น B

ลำดับสำคัญเหมือนบทที่ 10: ต้องเขียน `T` **ก่อน** jump เพราะหลัง jump เราอาจไม่ได้ทำอะไรอีกเลย

ระบบที่ update ตัวเองจำนวนมากใช้หลักเดียวกันนี้ เรียกว่า A/B update

### รุ่นของ QEMU

ดูรุ่นด้วย `qemu-system-aarch64 --version` QEMU ก่อนรุ่น 11.2 ไม่นับถอยหลัง แต่ reset ทันทีที่เปิด watchdog ในรุ่นนั้นเลือก `b` จะได้ `b did not come up` เสมอ แม้ B ไม่ได้เสีย `just prove 13` จะบอกเมื่อเจอรุ่นแบบนั้น และข้ามส่วนที่ B ทำงานได้ เราทดสอบส่วนนั้นด้วย QEMU 11.2 (ในเครื่องจำลอง): B ที่ค้างถูก reset หลัง 5 วินาที

### ลองแก้ดู

ใน `programs/boot.h` เปลี่ยนสูตร checksum ไป 1 bit

```diff
-    while (n--) { c ^= *p++; for (int i = 0; i < 8; i++) c = c >> 1 ^ (c & 1 ? 0xEDB88320 : 0); }
+    while (n--) { c ^= *p++; for (int i = 0; i < 8; i++) c = c >> 1 ^ (c & 1 ? 0xEDB88321 : 0); }
```

`just run 13` แล้วรอ 3 วินาที จะได้ `a: wrong sum` (ในเครื่องจำลอง) ไฟล์ไม่ได้เสีย แต่ผู้ตรวจคำนวณไม่เหมือนผู้สร้าง bootloader ไม่ยอมเริ่ม kernel ที่ตรวจไม่ผ่าน

ลองเสร็จแล้วใส่ `0xEDB88320` กลับ เพราะบทที่ 20 ใช้ `boot.h` ไฟล์เดียวกัน

### คำถาม

<details><summary>B เริ่มได้ หยุด watchdog เขียน W แล้วค้างหลังจากนั้น 1 นาที จะเกิดอะไร?</summary>

บอร์ดค้าง และครั้งหน้าก็เลือก B อีก เพราะจดไว้ว่าใช้ได้ kernel จริงจึงควรเปิด watchdog ไว้ตลอด แล้วคอยตั้งเวลาใหม่เป็นระยะตราบที่ยังทำงานปกติ แต่ยังมีทางออก: พิมพ์ a ภายใน 3 วินาทีตอนเปิดเครื่อง

</details>

## Code

### 13.1 Menu

[programs/13-menu.c:12](../programs/13-menu.c#L12)

```c
for (u32 begin = micros(); micros() - begin < 3000000; )
    if (!(REG(UART + 0x18) & 1 << 4))
        return REG(UART) | 32;
return usual;
```

ตรวจ UART ซ้ำจนครบ `3000000` microsecond มีตัวอักษรเข้ามาก็ return ทันที `| 32` เปลี่ยน B เป็น b ไม่มีใครกดก็ใช้ `usual`

### 13.2 Kernel A กับ B

[programs/13-menu.c:18](../programs/13-menu.c#L18)

```c
if (note[0] == 'T') {
    say("b did not come up, "); remember(0); }
char c = menu(note[0] == 'W' ? 'b' : 'a');
…
if (note[0] != 'W') remember('T');
```

`note` คือ 1 block บน card ก่อนรัน B เขียน `'T'` คือกำลังทดลอง เปิดครั้งถัดไปยังเป็น T แปลว่า B ค้าง จึงใช้ A ส่วน B ที่ทำงานได้เขียน `'W'` แล้วเป็นตัวหลัก

### 13.3 Watchdog

[programs/boot.h:29](../programs/boot.h#L29)

```c
REG(PM + 0x24) = 0x5A000000 | seconds << 16;
REG(PM + 0x1C) = 0x5A000000 | 0x20;
```

`PM + 0x24` คือ WDOG นับถอยหลัง 65536 ครั้งต่อวินาที ถึง 0 แล้ว chip reset เอง chip รับค่าเมื่อมี `0x5A000000` เท่านั้น ในเครื่องจำลองตั้ง 5 วินาที: B ค้าง แล้ว reset ที่ 5.0 วินาที

## รันดู

```
just prove 13          # build แล้วทดสอบในเครื่องจำลอง
just run 13         # เห็นผลใน Terminal หยุดด้วย Ctrl-A แล้ว X
```

## To do

- [ ] ใส่ kernel ที่ค้าง แล้วบอร์ดกลับมาใช้ kernel เดิมเอง

---

[← 12 Bootloader](12-bootloader.md) · [สารบัญ](README.md) · [14 Interrupt →](14-interrupt.md)

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) และ [course/lessons](https://github.com/nat-build-with-oracle/egg-os/tree/main/course/lessons) แก้ที่นั่นครับ</sub>
