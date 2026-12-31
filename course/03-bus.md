# บทที่ 3 Bus

Loop 1 Make it work · [← 2 GPIO register](02-gpio-register.md) · [สารบัญ](README.md) · [4 Framebuffer →](04-framebuffer.md)

[![บทที่ 3 Bus ทั้งบทในภาพเดียว](pictures/03-bus-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/03-bus.png)

<sub>กดที่ภาพเพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>

[![บทที่ 3 Bus: Overview และผัง](pictures/03-bus-1-overview.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/03-bus.png)

[![บทที่ 3 Bus: โค้ดจริงของแต่ละหัวข้อ](pictures/03-bus-2-code.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/03-bus.png)

## Overview

Bus คือสายสัญญาณกับข้อกำหนดการรับส่งข้อมูลระหว่างอุปกรณ์  
บทนี้ดูภาพรวมของทุก bus แล้วใช้งานจริงเฉพาะ UART รายละเอียดที่เหลืออยู่ใน Loop 5

- **3.1 Memory-mapped I/O**: CPU เข้าถึงอุปกรณ์ผ่าน address
- **3.2 ชนิดของ bus**: UART, I2C, SPI, SD, USB
- **3.3 ALT function**: ต่อ GPIO 14, 15 เข้ากับ UART
- **3.4 UART**: ส่งตัวอักษรผ่าน PL011

## Technical

```
             CPU                  3.1 Memory-mapped I/O
              │                       0x3F000000 ถึง 0x3FFFFFFF
              │                       เป็น register ของอุปกรณ์ ไม่ใช่ RAM
   ┌─────┬────┼────┬─────┐
   ▼     ▼    ▼    ▼     ▼
  UART  I2C  SPI  SD    USB       3.2 ชนิดของ bus
   │                                  UART 2 สาย: ข้อความ
   │                                  I2C 2 สาย, SPI 4 สาย: sensor, จอเล็ก
   │                                  SD 6 สาย: SD card
   │                                  USB 2 สาย: keyboard, LAN
   └──────────┐
              ▼
     ┌─────────────────┐
     │ GPFSEL1   +0x04 │          3.3 ALT function
     │ ALT0 = 100      │              GPIO 14 เป็น TX, GPIO 15 เป็น RX
     └────────┬────────┘
  ┌──────────►│
  │           ▼
  │        read FR                3.4 UART
  │           │                       TXFF = 1 คือ FIFO เต็ม ต้องรอ
  └── 1 ─── TXFF
              │ 0
              ▼
          write DR                    เขียนตัวอักษรที่ 0x3F201000
              │
              ▼
            Hello                     เห็นใน terminal ของคอมพิวเตอร์
```

## Code

### 3.1 Memory-mapped I/O

[programs/pi.h:3](../programs/pi.h#L3)

```c
#define REG(a) (*(volatile u32 *)(u64)(a))
```

`REG(a)` คืออ่านหรือเขียน 32 bit ที่ address a `volatile` ห้าม compiler ตัดหรือสลับการอ่านเขียน เพราะค่าใน register เปลี่ยนเองได้

### 3.2 ชนิดของ bus

[programs/pi.h:4](../programs/pi.h#L4)

```c
enum {
    MAILBOX = 0x3F00B880, GPIO = 0x3F200000,
    UART = 0x3F201000, SPI = 0x3F204000, I2C = 0x3F804000,
    EMMC = 0x3F300000, USB = 0x3F980000
};
```

แต่ละ bus มี controller ของตัวเองใน chip: `UART`, `SPI`, `I2C`, `USB` ส่วน `EMMC` ใช้กับ SD card CPU สั่งทุกตัวด้วยวิธีเดียวกัน คืออ่านเขียน register ต่างกันที่ address

### 3.3 ALT function

[programs/uart.inc:4](../programs/uart.inc#L4)

```asm
ldr  w1, [x0, #0x04]
bic  w1, w1, #(0x3F << 12)
orr  w1, w1, #(4 << 12)
orr  w1, w1, #(4 << 15)
str  w1, [x0, #0x04]
```

4 คือ 100 ในเลขฐานสอง: `#(4 << 12)` ตั้ง pin 14 เป็น ALT0 `#(4 << 15)` ตั้ง pin 15 เป็น ALT0 จากนั้นสอง pin นี้ต่อกับ UART ไม่ใช่ GPIO

### 3.4 UART

[programs/03-uart.S:11](../programs/03-uart.S#L11)

```asm
1:  ldr  w3, [x0, #0x18]
    tbnz w3, #5, 1b
    str  w2, [x0]
```

`tbnz` ตรวจ bit 5 ของ FR (TXFF) เป็น 1 คือ FIFO เต็ม ให้อ่านใหม่ ว่างแล้ว `str` เขียนตัวอักษรลง DR ที่ offset 0 จากนั้น UART ส่งออกสาย TX เอง

## รันดู

```
just prove 3          # build แล้วทดสอบในเครื่องจำลอง
just run 3          # เห็นผลใน Terminal หยุดด้วย Ctrl-A แล้ว X
```

## To do

- [ ] ส่งตัวอักษร A ออก UART บน QEMU
- [ ] เขียน puts() แล้วพิมพ์ Hello

---

[← 2 GPIO register](02-gpio-register.md) · [สารบัญ](README.md) · [4 Framebuffer →](04-framebuffer.md)

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) แก้ที่นั่นครับ</sub>
