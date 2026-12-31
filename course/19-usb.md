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

## บทเรียน

ไฟล์ที่ควรเปิดข้างบทนี้ อยู่ใน `programs/` คือ `19-usb.c`, `pi.h`

### ทำไม USB ถึงอยู่ท้ายสุด

UART ส่ง byte ออกสายได้ใน 1 คำสั่ง USB ต้องถามอุปกรณ์ก่อนว่าเป็นใคร ตั้ง address ให้ เลือกการทำงาน แล้วจึงเริ่มใช้ และอุปกรณ์ไม่มีสิทธิ์พูดเอง host ต้องถามทุกครั้ง

### Host controller

DWC2 เป็นวงจรที่ส่ง packet (ข้อมูลหนึ่งชุดบนสาย) ให้ เราเตรียม channel (ชุด register หนึ่งชุดสำหรับงานรับส่งหนึ่งงาน): ส่งไปที่อุปกรณ์ไหน endpoint (ช่องรับส่งหมายเลขหนึ่งภายในอุปกรณ์) ไหน ยาวเท่าไร ข้อมูลอยู่ที่ใดใน RAM แล้วเปิด bit 31 controller อ่านและเขียน RAM เองโดยไม่ผ่าน CPU เรียกว่า DMA มันใช้ bus address แบบเดียวกับ GPU ในบทที่ 4 จึงต้อง `| 0xC0000000`

`transfer` รอจน channel หยุด แล้วดูว่าสำเร็จหรือไม่

### Enumeration

1. จ่ายไฟให้ port รอจนมีอะไรเสียบ แล้ว reset port อุปกรณ์จะอยู่ที่ address 0
2. อ่าน 8 byte แรกของ device descriptor (ตารางที่อุปกรณ์ใช้บอกว่าตัวเองคืออะไร) เพื่อรู้ว่า packet ยาวได้เท่าไร ก่อนรู้ค่านี้ใช้ 8 ซึ่งทุกอุปกรณ์รับได้
3. ตั้ง address เป็น 1
4. อ่าน descriptor เต็ม ได้หมายเลขผู้ผลิตและรุ่น
5. อ่าน configuration เดินดูทีละส่วน หา class 3 (HID คืออุปกรณ์ที่คนใช้สั่งเครื่อง) protocol 1 (keyboard)
6. สั่งใช้ configuration นั้น และขอ report แบบง่าย 8 byte

คำขอแต่ละข้อผ่าน `control` มีสามช่วง: SETUP บอกว่าขออะไร DATA คือคำตอบ STATUS ยืนยันว่าได้รับ บางคำขอไม่มี DATA

เลขสองตัวแรกใน `control`

| ตัวที่ 1 | ความหมาย |
|---|---|
| 0x80 | อุปกรณ์เป็นฝ่ายส่งคำตอบ |
| 0x00 | เราสั่งอุปกรณ์ |
| 0x21 | เราสั่ง interface ชนิด HID |

ตัวที่ 2 คือ request: 5 SET_ADDRESS, 6 GET_DESCRIPTOR, 9 SET_CONFIGURATION, 11 SET_PROTOCOL (กับ 0x21)

### Report ของ keyboard

keyboard ไม่ได้ส่งตัวอักษร แต่ส่งสถานะว่าตอนนี้ปุ่มไหนถูกกดค้าง byte 0 คือ Shift, Ctrl และพวก byte 2 ถึง 7 คือปุ่มได้ถึง 6 ปุ่ม รหัส 4 คือ a, 5 คือ b ไม่ใช่ ASCII

เราจึงเทียบกับ report ก่อนหน้า ปุ่มที่เพิ่งปรากฏคือปุ่มที่เพิ่งกด ถ้าไม่เทียบ กดค้างครั้งเดียวจะได้ตัวอักษรซ้ำทุก report

ถ้าไม่มีอะไรใหม่ keyboard ตอบ NAK ไม่ใช่ error แค่ถามใหม่ใน 10 มิลลิวินาที USB เรียกการถามแบบนี้ว่า interrupt transfer แต่ไม่ใช่ interrupt ของ CPU แบบบทที่ 14 โปรแกรมเป็นคนวนถามเอง อุปกรณ์บอกรอบเวลาที่ต้องการไว้ใน endpoint descriptor `19-usb.c` ไม่อ่าน ใช้ 10 มิลลิวินาทีเสมอ และถือว่าเป็น endpoint หมายเลข 1 เมื่อสำเร็จต้องสลับ DATA0 กับ DATA1 ทุกครั้ง ทั้งสองฝั่งใช้ตรวจว่าไม่มี packet หายหรือซ้ำ

### ลองแก้ดู

ใน `programs/19-usb.c` ให้รหัส 4 เป็น A ตัวใหญ่

```diff
-static char letter(u8 code) { return code >= 4 && code < 30 ? 'a' + code - 4 : code == 0x2C ? ' ' : code == 0x28 ? '\n' : 0; }
+static char letter(u8 code) { return code >= 4 && code < 30 ? 'A' + code - 4 : code == 0x2C ? ' ' : code == 0x28 ? '\n' : 0; }
```

`just prove 19` บรรทัด `19-usb` ขึ้นต้นด้วย `WRONG` และลงท้ายว่า came: `'HELLO USB'` (ในเครื่องจำลอง) ส่วนบรรทัด `19-keyboard` เป็นอีกโปรแกรมหนึ่ง ยังได้ `ok` keyboard ส่งแค่รหัสปุ่ม ตัวอักษรเป็นสิ่งที่ driver ตัดสิน การเปลี่ยนภาษาของ keyboard ก็เกิดตรงนี้

ลองเสร็จแล้วใส่ `'a'` กลับ

### พิมพ์เอง

Terminal ของ `just run 19` คือสาย serial ไม่ใช่ USB keyboard พิมพ์เฉย ๆ จึงไม่มีอะไรขึ้น รอให้เห็น `class 3 keyboard` กด Ctrl-A แล้ว C เข้า monitor ของ QEMU สั่ง `sendkey h` จะเห็น `h` จาก kernel ขึ้นต่อท้าย `(qemu)` กด Ctrl-A แล้ว C อีกครั้งเพื่อออกจาก monitor (ในเครื่องจำลอง)

### ยังไม่ครบ

driver นี้ผ่านกับ keyboard จำลองที่เสียบตรงกับบอร์ด keyboard จริงจำนวนมากใช้ความเร็วต่ำ และหลายคนเสียบผ่าน hub `19-keyboard.c` กับ `usb.h` ผ่าน hub จำลองได้แล้ว ส่วนความเร็วต่ำเขียนไว้แต่[ยังรอคนลองกับของจริง](https://github.com/nat-build-with-oracle/egg-os/issues/6) และบน Raspberry Pi 3 B กับ 3 B+ ช่อง USB ทุกช่องอยู่หลัง hub ที่อยู่บนบอร์ด `19-usb.c` จึงใช้กับสองรุ่นนั้นไม่ได้ `19-usb.c` ยังไม่ได้ลองบนบอร์ดจริงรุ่นไหนเลย

### คำถาม

<details><summary>จะรองรับ Shift ต้องดู byte ไหน?</summary>

byte 0 bit 1 คือ Shift ซ้าย bit 5 คือ Shift ขวา ถ้า bit ใด bit หนึ่งเป็น 1 (`now[0] & 0x22`) ให้พิมพ์ตัวใหญ่ ลองเพิ่มใน `19-usb.c` แล้ว `sendkey shift-h` ใน monitor ของ QEMU ใช้ทดสอบได้

</details>

## Code

### 19.1 Host controller

[programs/19-usb.c:37](../programs/19-usb.c#L37)

```c
REG(CONFIG) |= 1 << 29; rest(50000);
REG(AHB) = 1 << 5;
…
while (!(REG(PORT) & 1)) {}
rest(100000);
REG(PORT) = 1 << 12 | 1 << 8; rest(50000);
REG(PORT) = 1 << 12; rest(20000);
```

`1 << 29` ให้ DWC2 เป็นฝั่ง host `1 << 5` ให้อ่านเขียน RAM เอง (DMA) รอ bit 0 ของ PORT คือมีอุปกรณ์เสียบ แล้วสั่ง port reset ด้วย `1 << 8` นาน 50 ms อุปกรณ์จะตอบที่ address 0

### 19.2 Enumeration

[programs/19-usb.c:55](../programs/19-usb.c#L55)

```c
control(0x80, 6, 0x100, d, 8);
if (d[7] == 16 || d[7] == 32 || d[7] == 64) packet = d[7];
control(0x00, 5, 1, 0, 0); address = 1; rest(10000);
…
control(0x80, 6, 0x200, d, all);
…
control(0x00, 9, d[5], 0, 0);
```

ค่าที่สองคือ request: 6 คือ GET_DESCRIPTOR `0x100` ถามอุปกรณ์ `0x200` ถาม configuration, 5 คือ SET_ADDRESS, 9 คือ SET_CONFIGURATION หลังจากนี้อุปกรณ์จึงเริ่มทำงาน

### 19.3 HID

[programs/19-usb.c:73](../programs/19-usb.c#L73)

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

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) และ [course/lessons](https://github.com/nat-build-with-oracle/egg-os/tree/main/course/lessons) แก้ที่นั่นครับ</sub>
