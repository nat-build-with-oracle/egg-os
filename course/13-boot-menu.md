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

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) แก้ที่นั่นครับ</sub>
