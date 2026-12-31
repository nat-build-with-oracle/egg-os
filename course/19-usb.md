# บทที่ 19 USB

Loop 5 Bus และอุปกรณ์ · [← 18 I2C, SPI](18-i2c-spi.md) · [สารบัญ](README.md) · [20 Network →](20-network.md)

[![บทที่ 19 USB ทั้งบทในภาพเดียว](pictures/19-usb-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/19-usb.png)

<sub>กดที่ภาพเพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>

[![บทที่ 19 USB: Overview และผัง](pictures/19-usb-1-overview.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/19-usb.png)

[![บทที่ 19 USB: โค้ดจริงของแต่ละหัวข้อ](pictures/19-usb-2-code.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/19-usb.png)

## Overview

USB มีหลายชั้นที่สุดใน 5 bus ท้ายบทต่อ keyboard กับบอร์ดได้โดยตรง

- **19.1 Host controller**: DWC2
- **19.2 Enumeration**: descriptor, address, configuration
- **19.3 HID**: report 8 byte ของ keyboard

## Technical

```
           plug in                19.1 Host controller
              │                       DWC2 ที่ 0x3F980000
              ▼
          port reset
              │
              ▼
     ┌─────────────────┐
     │ GET_DESCRIPTOR  │          19.2 Enumeration
     │ SET_ADDRESS     │              ถามชนิดอุปกรณ์, กำหนด address
     │ SET_CONFIG      │              แล้วเปิดใช้งาน
     └────────┬────────┘
              ▼
        class 3 = HID                 HID คือ keyboard, mouse
              │
  ┌──────────►│
  │           ▼
  │      interrupt IN             19.3 HID
  │           │                       ถามตามรอบเวลาที่อุปกรณ์กำหนด
  │           ▼
  │     report 8 byte                 byte 0 = Shift, Ctrl, Alt
  │           │                       byte 2-7 = key ที่กดอยู่
  │           ▼
  │      0x04 = 'a'                   แปลง key code เป็นตัวอักษร
  └───────────┘
```

## Code

### 19.1 Host controller

[programs/19-usb.c:27](../programs/19-usb.c#L27)

```c
REG(CONFIG) |= 1 << 29; rest(50000);
REG(AHB) = 1 << 5;
…
while (!(REG(PORT) & 1)) {}
REG(PORT) = 1 << 12 | 1 << 8; rest(50000);
REG(PORT) = 1 << 12; rest(20000);
```

`1 << 29` ให้ DWC2 เป็นฝั่ง host `1 << 5` ให้อ่านเขียน RAM เอง (DMA) รอ bit 0 ของ PORT คือมีอุปกรณ์เสียบ แล้วสั่ง port reset ด้วย `1 << 8` นาน 50 ms อุปกรณ์จะตอบที่ address 0

### 19.2 Enumeration

[programs/19-usb.c:40](../programs/19-usb.c#L40)

```c
control(0x80, 6, 0x100, d, 8); packet = d[7];
control(0x00, 5, 1, 0, 0); address = 1; rest(10000);
…
control(0x80, 6, 0x200, d, d[2] | d[3] << 8);
…
control(0x00, 9, d[5], 0, 0);
```

ค่าที่สองคือ request: 6 คือ GET_DESCRIPTOR `0x100` ถามอุปกรณ์ `0x200` ถาม configuration, 5 คือ SET_ADDRESS, 9 คือ SET_CONFIGURATION หลังจากนี้อุปกรณ์จึงเริ่มทำงาน

### 19.3 HID

[programs/19-usb.c:55](../programs/19-usb.c#L55)

```c
if (!transfer(1, 1, pid, now, 8)) continue;
pid = DATA0 + DATA1 - pid;
for (int i = 2; i < 8; i++) {
    int held = 0;
    for (int k = 2; k < 8; k++) held |= now[i] == before[k];
    if (now[i] && !held && letter(now[i])) put(letter(now[i]));
```

ถามทุก 10 ms: ไม่มีอะไรเปลี่ยน อุปกรณ์ตอบ NAK จึง `continue` มี report ใหม่ เทียบ byte 2-7 กับครั้งก่อน `!held` คือ key ที่เพิ่งกด แล้ว `letter` แปลง key code เป็นตัวอักษร

## รันดู

```
just prove 19          # build แล้วทดสอบในเครื่องจำลอง
just run 19         # เห็นผลใน Terminal หยุดด้วย Ctrl-A แล้ว X
```

## To do

- [ ] ต่อ USB keyboard กับบอร์ดแล้วพิมพ์ได้โดยไม่ใช้คอมพิวเตอร์

---

[← 18 I2C, SPI](18-i2c-spi.md) · [สารบัญ](README.md) · [20 Network →](20-network.md)

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) แก้ที่นั่นครับ</sub>
