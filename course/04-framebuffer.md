# บทที่ 4 Framebuffer

Loop 1 Make it work · [← 3 Bus](03-bus.md) · [สารบัญ](README.md) · [5 Text console →](05-text-console.md)

[![บทที่ 4 Framebuffer ทั้งบทในภาพเดียว](pictures/04-framebuffer-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/04-framebuffer.png)

<sub>กดที่ภาพเพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>

[![บทที่ 4 Framebuffer: Overview และผัง](pictures/04-framebuffer-1-overview.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/04-framebuffer.png)

[![บทที่ 4 Framebuffer: โค้ดจริงของแต่ละหัวข้อ](pictures/04-framebuffer-2-code.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/04-framebuffer.png)

## Overview

Framebuffer คือ memory ที่ถูกส่งไปแสดงบนจอตลอดเวลา เขียนค่าสีลงไปแล้วภาพเปลี่ยน

- **4.1 Mailbox**: ส่ง request ให้ firmware
- **4.2 Framebuffer**: base และ pitch ที่ firmware ตอบ
- **4.3 Pixel**: คำนวณ address จาก x, y และลำดับสี
- **4.4 การวาด**: จุด, สี่เหลี่ยม, เติมเต็มจอ

## Technical

```
     ┌─────────────────┐
     │ request         │          4.1 Mailbox
     │ 640 x 480       │              request ต้อง align 16 byte
     │ 32 bit          │              ส่ง address ของ request
     └────────┬────────┘              ไปที่ 0x3F00B8A0, channel 8
              ▼
          firmware
              │
              ▼
     ┌─────────────────┐
     │ base            │          4.2 Framebuffer
     │ pitch = 2560    │              base = address ของ pixel แรก
     └────────┬────────┘              pitch = จำนวน byte ต่อ 1 แถว
              ▼
       base + y * pitch           4.3 Pixel
            + x * 4                   1 pixel = 4 byte
              │                       ลำดับสีสั่งด้วย tag 0x48006
              │                       ไม่สั่ง: แดงกับน้ำเงินสลับกัน (QEMU)
              ▼
     ┌─────────────────┐
     │                 │          4.4 การวาด
     │     #######     │              loop y, loop x
     │     #######     │              เขียนค่าสีทีละ pixel
     │                 │
     └─────────────────┘
```

## Code

### 4.1 Mailbox

[programs/screen.h:24](../programs/screen.h#L24)

```c
while (REG(MAILBOX + 0x18) & 0x80000000) {}
REG(MAILBOX + 0x20) = (u32)(u64)ask | 8;
while (REG(MAILBOX + 0x18) & 0x40000000) {}
```

รอจน mailbox ไม่เต็ม แล้วเขียน address ของ `ask` 4 bit ล่างว่างเพราะ align 16 byte จึงใช้ใส่ channel `8` firmware เขียนคำตอบกลับลงใน `ask`

### 4.2 Framebuffer

[programs/screen.h:28](../programs/screen.h#L28)

```c
base = ask[23] & 0x3FFFFFFF;
pitch = ask[28];
```

firmware ตอบเป็น bus address `0x3FFFFFFF` ตัด 2 bit บนออก ได้ address ที่ CPU ใช้ `pitch` คือจำนวน byte ต่อแถว ในเครื่องจำลองได้ 2560

### 4.3 Pixel

[programs/screen.h:10](../programs/screen.h#L10)

```c
0x48006, 4, 0, 0,
…
REG(base + j * pitch + i * 4) = colour;
```

แถว `j` อยู่ห่างจาก base เท่ากับ `j * pitch` byte pixel ที่ `i` ห่างไปอีก `i * 4` byte ส่วน tag `0x48006` กำหนดลำดับสี ค่าสีจึงเขียนเป็น 0xRRGGBB ได้

### 4.4 การวาด

[programs/screen.h:16](../programs/screen.h#L16)

```c
static void box(u32 x, u32 y, u32 w, u32 h, u32 colour) {
    for (u32 j = y; j < y + h; j++)
        for (u32 i = x; i < x + w; i++)
            REG(base + j * pitch + i * 4) = colour;
}
```

loop `j` คือแถว loop `i` คือ pixel ในแถว สี่เหลี่ยมและการเติมเต็มจอใช้ function เดียวกัน ต่างกันที่ `w` กับ `h`

## รันดู

```
just prove 4          # build แล้วทดสอบในเครื่องจำลอง
just screen 4       # เปิดจอเป็นหน้าต่าง พิมพ์ใน Terminal
```

## To do

- [ ] เติมสีเต็มจอ 640 x 480
- [ ] วาดสี่เหลี่ยมกลางจอ

---

[← 3 Bus](03-bus.md) · [สารบัญ](README.md) · [5 Text console →](05-text-console.md)

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) แก้ที่นั่นครับ</sub>
