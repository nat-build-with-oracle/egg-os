# บทที่ 3 Bus

Loop 1 Make it work · [← 2 GPIO register](02-gpio-register.md) · [สารบัญ](README.md) · [4 Framebuffer →](04-framebuffer.md)

[![บทที่ 3 Bus ทั้งบทในภาพเดียว](pictures/03-bus-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/03-bus.png)

<sub>กดที่ภาพเพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>

[![บทที่ 3 Bus: Overview และผัง](pictures/03-bus-1-overview.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/03-bus.png)

[![บทที่ 3 Bus: โค้ดจริงของแต่ละหัวข้อ](pictures/03-bus-2-code.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/03-bus.png)

## Overview

Bus คือสายสัญญาณกับข้อกำหนดการรับส่งข้อมูลระหว่างอุปกรณ์  
บทนี้ใช้งานจริงเฉพาะ UART ส่วน SD อยู่ในบทที่ 8, I2C กับ SPI บทที่ 18 และ USB บทที่ 19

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

## บทเรียน

เปิดไฟล์เหล่านี้ใน `programs/` ไว้ข้าง ๆ: `uart.inc`, `03-uart.S`

### CPU คุยกับอุปกรณ์อื่นอย่างไร

ในบทที่ 2 เราเปลี่ยนไฟทีละ pin การส่งข้อความต้องส่งหลาย bit ตามจังหวะที่ผู้รับรู้ล่วงหน้า ข้อกำหนดของสายและจังหวะนี้เรียกว่า bus ใน chip มีวงจรที่ทำงานนี้ให้ CPU แค่เขียน 1 byte ลง register วงจรส่งออกไปทีละ bit เอง

UART (universal asynchronous receiver/transmitter) เรียบง่ายที่สุดใน 5 bus ของหลักสูตรนี้ บทนี้ใช้งานจริงเฉพาะ UART ส่วน SD อยู่บทที่ 8, I2C กับ SPI บทที่ 18 และ USB บทที่ 19 UART มีสายส่ง (TX) กับสายรับ (RX) ไม่มีสาย clock ทั้งสองฝั่งจึงต้องตกลงความเร็วไว้ก่อน

### ความเร็ว 115200

ความเร็วของ UART นับเป็น baud ในที่นี้ 115200 baud คือ 115200 bit ต่อวินาที บนบอร์ดจริง firmware ตั้ง clock ของ UART เป็น 48 MHz ตามบรรทัด `init_uart_clock=48000000` ใน `config.txt` โปรแกรมของเราไม่ได้ตั้งเองและไม่ได้ถาม UART ใช้ 16 รอบของ clock ที่หารแล้วต่อ 1 bit ตัวหารจึงเป็น 48000000 / (16 x 115200) = 26.04

- IBRD เก็บส่วนจำนวนเต็ม: 26
- FBRD เก็บเศษ คิดเป็นส่วนใน 64: 0.04 x 64 ได้ประมาณ 3

แต่ละตัวอักษรใช้ 10 bit คือ start 1, ข้อมูล 8, stop 1 จึงส่งได้ไม่เกิน 11,520 ตัวอักษรต่อวินาที

### register ของ UART

UART0 (ชื่อวงจรคือ PL011) เริ่มที่ 0x3F201000

| register | offset | ใช้ทำอะไร |
|---|---|---|
| DR | 0x00 | ข้อมูล: เขียนคือส่ง อ่านคือรับ |
| FR | 0x18 | สถานะ เช่น FIFO เต็มหรือว่าง |
| IBRD, FBRD | 0x24, 0x28 | ความเร็ว |
| LCRH | 0x2C | รูปแบบ: จำนวน bit และเปิด FIFO |
| CR | 0x30 | เปิดปิด UART |

### ต่อ pin เข้ากับ UART

GPIO 14 และ 15 เป็น pin ธรรมดาจนกว่าเราจะเลือก ALT0 (ค่า 100) แล้วจึงต่อเข้ากับวงจร UART โค้ดยังตั้ง pin 32 และ 33 เป็น input ด้วย เพราะบนบอร์ดจริง Bluetooth ใช้ UART ตัวเดียวกันผ่านสอง pin นี้

### ส่งทีละตัว

CPU เร็วกว่าสายมาก UART จึงมี FIFO เก็บตัวอักษรที่รอส่ง (FIFO คือคิวที่เข้าก่อนออกก่อน) ก่อนเขียนต้องดู bit 5 (TXFF) ใน FR (flag register คือ register บอกสถานะของ UART) ถ้าเป็น 1 แปลว่า FIFO เต็ม ต้องรอ บนสายจริง ถ้าไม่ตรวจ ตัวอักษรจะหายไปบางตัวเมื่อข้อความยาว ในเครื่องจำลอง ลบการตรวจนี้แล้วส่ง 200 กว่าตัวยังได้ครบ

`ldrb w2, [x1], #1` อ่าน 1 byte แล้วเลื่อน `x1` ไปตัวถัดไปในคำสั่งเดียว ข้อความจบด้วย byte 0 ซึ่ง `.asciz` เติมให้ `cbz` (กระโดดถ้าค่าเป็น 0) เห็น 0 แล้วจึงหยุด ส่วน `str` ที่เขียนตัวอักษร เขียนลง DR (data register)

ตั้งแต่บทนี้ kernel พูดกับเราได้ เมื่อบทต่อไปทำงานผิด การพิมพ์ค่าออก UART คือเครื่องมือหาสาเหตุที่ใช้บ่อยที่สุด

### ลองแก้ดู

ใน `programs/uart.inc` ลบสองบรรทัดที่เลือก ALT0

```diff
-    orr  w1, w1, #(4 << 12)         // pin 14 = 100 = ALT0: TX
-    orr  w1, w1, #(4 << 15)         // pin 15 = 100 = ALT0: RX
```

`just prove 3` ยังได้ `Hello` ในเครื่องจำลอง QEMU ไม่ได้ดูว่า pin ต่อกับ UART หรือยัง บนบอร์ดจริง pin จะเป็น input ข้อความจึงไม่ควรออกมาที่สาย (ยังไม่ได้ลองบนบอร์ด) ความผิดแบบนี้เครื่องจำลองหาไม่เจอ ใส่สองบรรทัดกลับก่อนไปบทต่อไป

### คำถาม

<details><summary>ทำไมต้องปิด UART (CR = 0) ก่อนตั้งค่า?</summary>

การเปลี่ยนความเร็วหรือรูปแบบระหว่างที่กำลังส่ง ทำให้ bit ที่เหลือออกไปผิดจังหวะ จึงปิดก่อน ตั้งค่า แล้วเปิดเป็นขั้นสุดท้ายด้วย 0x301 คือเปิดทั้งวงจร การส่ง และการรับ

</details>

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

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) และ [course/lessons](https://github.com/nat-build-with-oracle/egg-os/tree/main/course/lessons) แก้ที่นั่นครับ</sub>
