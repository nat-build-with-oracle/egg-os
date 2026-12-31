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

## บทเรียน

เปิดไฟล์เหล่านี้ใน `programs/` ไว้ข้าง ๆ: `screen.h`, `04-framebuffer.c`, `pi.h`

### จอคือ memory

จอไม่ได้รับคำสั่งวาด วงจรวิดีโออ่าน memory ช่วงหนึ่งซ้ำตลอดเวลา แล้วส่งค่าสีไปที่จอ memory ช่วงนั้นคือ framebuffer เขียนค่าใหม่ลงไป ภาพก็เปลี่ยนในรอบถัดไป

ปัญหาคือ CPU ไม่ใช่ผู้ตั้งค่าวงจรวิดีโอ firmware ที่รันอยู่ใน GPU เป็นผู้ทำ เราจึงต้องขอ

### ส่ง request ทาง mailbox

mailbox คือ register ชุดหนึ่งที่ CPU กับ firmware ใช้ส่งข้อความหากัน เริ่มที่ 0x3F00B880

| offset | ใช้ทำอะไร |
|---|---|
| +0x00 | อ่านคำตอบ |
| +0x18 | สถานะของช่องรับ: bit 30 = ว่าง ยังไม่มีคำตอบ |
| +0x38 | สถานะของช่องส่ง: bit 31 = เต็ม ต้องรอก่อนเขียน |
| +0x20 | เขียนเพื่อส่ง |

ช่องรับกับช่องส่งมีสถานะแยกกัน ทุกการรอมีเวลาจำกัด 1 วินาที ถ้า firmware ไม่ตอบ โปรแกรมจะไม่ค้าง

`ask` ใน `screen.h` เป็น array ที่มีคำขอหลายข้อต่อกัน แต่ละข้อเรียกว่า tag มีหมายเลข ขนาด และช่องว่างสำหรับคำตอบ เราขอขนาดจอ 640 x 480, 32 bit ต่อ pixel, ลำดับสี, ที่อยู่ของ framebuffer และ pitch (จำนวน byte ในหนึ่งแถว)

array เริ่มด้วยความยาวทั้งก้อนและรหัสคำขอ (0) ตามด้วย tag ต่อกัน จบด้วย 0 แต่ละ tag เรียงเป็น หมายเลข, ขนาดช่องค่า, รหัส (ส่งเป็น 0), ค่า คำตอบของ firmware เขียนทับช่องค่า เมื่อนับช่องจาก 0 จึงอ่าน address ของ framebuffer ที่ `ask[23]` และ pitch ที่ `ask[28]`

เขียน address ของ array ลง mailbox แล้วรอ firmware เขียนคำตอบลงใน array เดิม

- address ต้องหารด้วย 16 ลงตัว เพราะ 4 bit ล่างใช้บอก channel (8) `BUFFER` ใน `pi.h` สั่ง compiler ให้จัดให้
- `volatile` บอก compiler (โปรแกรมที่แปลง C เป็นคำสั่งของ CPU) ว่าค่าใน array เปลี่ยนได้โดยที่โค้ดเราไม่ได้เขียน จึงต้องอ่านจาก memory จริงทุกครั้ง
- GPU คือ processor อีกตัวใน chip ที่รัน firmware มันเห็น RAM เดียวกันด้วยเลข address อีกชุด เรียกว่า bus address address ที่ได้กลับมาเป็นแบบนี้ 2 bit บนบอกว่าจะผ่าน cache ของ GPU หรือไม่ CPU ต้องตัด 2 bit บนออกด้วย `& 0x3FFFFFFF`

### จาก x, y เป็น address

```
address = base + y * pitch + x * 4
```

pixel หนึ่งใช้ 4 byte ส่วน pitch คือจำนวน byte ในหนึ่งแถว ในเครื่องจำลองได้ 2560 ซึ่งเท่ากับ 640 x 4 พอดี แต่ firmware มีสิทธิ์เติมที่ว่างท้ายแถว จึงต้องใช้ค่าที่ตอบมา ไม่คำนวณเอง

ตัวอย่าง: จุดกลางจอ (320, 240) อยู่ห่างจาก base 240 x 2560 + 320 x 4 = 615,680 byte

`box` วนสองชั้นเพื่อเขียนสีลงทุกจุดของสี่เหลี่ยม การล้างจอคือ `box` ที่ใหญ่เท่าจอ

### ลองแก้ดู

ใน `programs/screen.h` เปลี่ยนลำดับสีจาก 0 เป็น 1

```diff
-    0x48006, 4, 0, 0,                               // order of the colours: 0xRRGGBB
+    0x48006, 4, 0, 1,
```

`just prove 4` จะแสดง `0x2060C0 is shown as rgb(192, 96, 32)` ในเครื่องจำลอง จากเดิม `rgb(32, 96, 192)` พื้นสีน้ำเงินกลายเป็นสีส้ม เพราะแดงกับน้ำเงินสลับที่กัน ดูด้วยตาได้ด้วย `just screen 4`

### คำถาม

<details><summary>ทำไมสีขาวกลางจอไม่เปลี่ยนในการทดลองนี้?</summary>

สีขาวคือ 0xFFFFFF แดงกับน้ำเงินเท่ากัน สลับกันแล้วได้ค่าเดิม ถ้าทดสอบด้วยสีขาวอย่างเดียว จะไม่มีทางรู้ว่าลำดับสีผิด

</details>

## Code

### 4.1 Mailbox

[programs/screen.h:26](../programs/screen.h#L26)

```c
REG(MAILBOX + 0x20) = mine;
while (answer != mine && micros() - begin < 1000000)
  if (!(REG(MAILBOX + 0x18) & 0x40000000)) answer = REG(MAILBOX);
```

`mine` คือ address ของคำขอรวมกับ channel 8 ซึ่งใช้ 4 bit ล่างที่ว่างเพราะ align 16 byte เขียนที่ `MAILBOX + 0x20` แล้วรอ `answer` ที่เป็นของเรา ไม่เกิน 1 วินาที firmware เขียนคำตอบลงในคำขอเดิม

### 4.2 Framebuffer

[programs/screen.h:29](../programs/screen.h#L29)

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

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) และ [course/lessons](https://github.com/nat-build-with-oracle/egg-os/tree/main/course/lessons) แก้ที่นั่นครับ</sub>
