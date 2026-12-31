# บทที่ 18 I2C, SPI

Loop 5 Bus และอุปกรณ์ · [← 17 System call](17-system-call.md) · [สารบัญ](README.md) · [19 USB →](19-usb.md)

[![บทที่ 18 I2C, SPI ทั้งบทในภาพเดียว](pictures/18-i2c-spi-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/18-i2c-spi.png)

<sub>กดที่ภาพเพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>

[![บทที่ 18 I2C, SPI: Overview และผัง](pictures/18-i2c-spi-1-overview.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/18-i2c-spi.png)

[![บทที่ 18 I2C, SPI: โค้ดจริงของแต่ละหัวข้อ](pictures/18-i2c-spi-2-code.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/18-i2c-spi.png)

## Overview

สอง bus ที่ sensor และจอขนาดเล็กใช้ ศึกษาถึงระดับสัญญาณ

- **18.1 I2C**: start, address 7 bit, ACK, stop
- **18.2 SPI**: clock, mode, chip select
- **18.3 Driver**: อ่าน sensor 1 ตัว

## Technical

```
            START                 18.1 I2C
              │                       2 สาย: SDA, SCL
              ▼
      address 0x48, W                 address 7 bit กับทิศทาง 1 bit
              │
              ▼
             ACK                      อุปกรณ์ที่ address ตรงกันตอบ
              │
              ▼
         register 0                   เลือกค่าที่จะอ่าน
              │
              ▼
        STOP, START                   จบการเขียน แล้วเริ่มการอ่าน
              │
              ▼
      address 0x48, R
              │
              ▼
          0x19 0x00               18.3 Driver
              │                       TMP105: 0x1900 = 25.0 C
              ▼
             STOP

            CS = 0                18.2 SPI
              │                       4 สาย: SCLK, MOSI, MISO, CS
              │                       เลือกอุปกรณ์ด้วย CS ไม่มี address
              ▼
           8 clock                    ส่ง 8 bit และรับ 8 bit พร้อมกัน
              │
              ▼
            CS = 1
```

## บทเรียน

ไฟล์ที่ควรเปิดข้างบทนี้ อยู่ใน `programs/` คือ `18-i2c.c`, `18-spi.c`, `pi.h`

### สอง bus สำหรับอุปกรณ์เล็ก

sensor และจอเล็กส่วนใหญ่ใช้ I2C หรือ SPI ต่างจาก UART ตรงที่มีสาย clock ฝั่ง Raspberry Pi เป็นผู้กำหนดจังหวะ อุปกรณ์อ่านจังหวะจากสายนี้ สองฝั่งจึงไม่ต้องตั้งความเร็วให้ตรงกันแบบ UART แต่ต้องไม่เร็วเกินที่อุปกรณ์รับได้

| | I2C | SPI |
|---|---|---|
| สาย | SDA, SCL | SCLK, MOSI, MISO และ CE ต่ออุปกรณ์ |
| เลือกอุปกรณ์ด้วย | address 7 bit | สาย CE ของแต่ละตัว |
| ทิศทาง | ทีละทิศ | ส่งและรับพร้อมกัน |
| รู้ว่ามีผู้รับไหม | รู้ จาก ACK | ไม่รู้ |

โปรแกรมตั้ง pin เป็น ALT0 ก่อน: I2C ใช้ GPIO 2 (SDA) และ 3 (SCL) ส่วน SPI ใน `18-spi.c` ใช้ GPIO 8 ถึง 11

### I2C

การส่งเริ่มด้วย START ตามด้วย address 7 bit และ 1 bit บอกว่าอ่านหรือเขียน อุปกรณ์ที่มี address นั้นตอบ ACK (ACK คือ bit ที่ผู้รับตอบว่าได้รับแล้ว) แล้วจึงส่งข้อมูลทีละ byte จบด้วย STOP

sensor TMP105 อยู่ที่ 0x48 การอ่านอุณหภูมิทำสองรอบ: เขียน 1 byte บอกว่าต้องการ register 0 แล้วอ่าน 2 byte controller ใน chip ทำ START, ACK และ STOP ให้ เราตั้ง `LENGTH`, `ADDRESS` แล้วสั่งเริ่ม

`just run 18` พิมพ์ `read 0000` ซ้ำ ๆ เพราะ sensor จำลองเริ่มที่ 0 องศา หยุดด้วย Ctrl-A แล้ว X ส่วน `just prove 18` ตั้งอุณหภูมิของ sensor จำลองเป็น 25 องศา แล้วได้ `read 1900` byte แรกคือองศาเต็ม 0x19 = 25 byte ที่สองคือเศษ

### SPI

สายเลือกอุปกรณ์เรียกได้หลายชื่อ: chip select, CS หรือบน Raspberry Pi คือ CE0, CE1 เป็น 0 เมื่อเลือก

SPI mode คือข้อตกลงว่า SCLK พักที่ 0 หรือ 1 และอ่าน bit ที่ขอบไหน สองฝั่งต้องตรงกัน โปรแกรมนี้ใช้ mode 0: พักที่ 0 อ่านที่ขอบขาขึ้น

ใน register `CS`: bit 7 (TA) เริ่มการส่งและดึง CE ลง, bit 4 กับ 5 ล้าง FIFO, bit 16 (DONE) ส่งครบแล้ว

ทุก clock มี 1 bit ออกและ 1 bit เข้า จะรับ 1 byte จึงต้องส่ง 1 byte เสมอ แม้ไม่มีอะไรจะบอก `exchange(0)` คือส่ง 0 เพื่อให้ได้คำตอบ

ส่ง 0x9F ถาม flash memory ว่าคือใคร แล้วแลกอีก 3 ครั้ง ได้ `ef4014` ef คือผู้ผลิต Winbond ทั้งสี่ byte ต้องอยู่ในช่วงที่ CE เป็น 0 ต่อเนื่องกัน พอ CE กลับเป็น 1 อุปกรณ์ถือว่าจบคำสั่ง

`just run 18` เปิดเฉพาะโปรแกรม I2C ผลของ SPI ในเครื่องจำลองดูจาก `just prove 18`

### รอให้ถูกสิ่ง

ใน `STATUS` ของ I2C: `wait(2)` รอ bit 1 (DONE คือจบการส่ง), `wait(0x20)` รอ bit 5 (RXD คือมี byte ใน FIFO), 0x300 คือ bit 8 (ERR ไม่มี ACK) และ bit 9 (CLKT อุปกรณ์ดึง clock ค้างนานเกิน) ส่วน `CONTROL` = 0x8080 คือเปิด controller (bit 15) และสั่ง START (bit 7)

`wait` ออกจากวงได้สองทาง: ได้สิ่งที่รอ หรือเกิด error ถ้ารออย่างแรกอย่างเดียว sensor ที่หลุดสายทำให้ kernel ค้าง นี่แก้ปัญหา polling ในบทที่ 2 ได้ส่วนหนึ่ง

### ต่อของจริง

โปรแกรมสองตัวนี้พิมพ์ทาง UART ไม่เปิดจอ การแสดงค่าบนจอใน To do เป็นงานต่อยอด และยังไม่ได้ลองบนบอร์ดจริง

| สาย | GPIO | ขาบน header |
|---|---|---|
| TMP105: SDA, SCL | 2, 3 | 3, 5 |
| flash: CE0, MISO, MOSI, SCLK | 8, 9, 10, 11 | 24, 21, 19, 23 |
| ไฟ 3.3 V, GND | | 1, 6 |

ใช้ไฟ 3.3 V เท่านั้น ห้ามใช้ 5 V

### ลองแก้ดู

ใน `programs/18-i2c.c` เรียก address ที่ไม่มีใครอยู่

```diff
-    REG(ADDRESS) = 0x48;
+    REG(ADDRESS) = 0x49;
```

`just run 18` ได้ `error ffff` ซ้ำ ๆ (ในเครื่องจำลอง) ไม่มีใครตอบ ACK controller ตั้ง bit error ค่า ffff ไม่ใช่อุณหภูมิ driver ต้องดู error ก่อนใช้ค่าเสมอ QEMU รุ่นเก่า เช่น 8.2 ไม่มีสองอุปกรณ์นี้ `prove` จะบอกว่า skip

ลองเสร็จแล้วใส่ `0x48` กลับ

### คำถาม

<details><summary>จะหาว่ามีอุปกรณ์อะไรอยู่บน I2C bus บ้างได้อย่างไร?</summary>

ลองเรียกทุก address ตั้งแต่ 0x08 ถึง 0x77 ตัวไหนตอบ ACK แปลว่ามีอุปกรณ์อยู่ โปรแกรม `i2cdetect` บน Linux ทำแบบนี้ SPI ทำไม่ได้ เพราะไม่มี ACK

</details>

## Code

### 18.1 I2C

[programs/18-i2c.c:5](../programs/18-i2c.c#L5)

```c
static void start(u32 bytes, u32 read) {
    REG(STATUS) = 0x302;
    REG(LENGTH) = bytes;
    REG(CONTROL) = 0x8080 | read;
}
…
REG(ADDRESS) = 0x48;
```

`0x8080` เปิด controller และสั่ง START จากนั้น controller ส่ง address `0x48` กับทิศทาง `read` รอ ACK และส่ง STOP เอง ไม่มีอุปกรณ์ตอบ: bit error ใน STATUS เป็น 1

### 18.3 Driver

[programs/18-i2c.c:14](../programs/18-i2c.c#L14)

```c
start(1, 0); REG(FIFO) = 0; wait(2);
start(2, 1);
for (int i = 0; i < 2; i++) {
    wait(0x20); value = value << 8 | REG(FIFO); }
```

`start(1, 0)` เขียน 1 byte เพื่อเลือก register 0 `start(2, 1)` อ่าน 2 byte byte แรกเป็นส่วนบน ในเครื่องจำลองได้ 0x1900 หารด้วย 256 คือ 25.0 C

### 18.2 SPI

[programs/18-spi.c:5](../programs/18-spi.c#L5)

```c
static u8 exchange(u8 out) {
    REG(FIFO) = out;
    while (!(REG(CS) & 1 << 16)) {}
    return REG(FIFO);
}
…
REG(CLK) = 256;
REG(CS) = 1 << 7 | 3 << 4;
```

`REG(CLK)` กำหนดความถี่ `1 << 7` ทำให้ chip select เป็น 0 `exchange` ส่ง 1 byte และรับ 1 byte ใน 8 clock เดียวกัน `1 << 16` คือส่งครบแล้ว ในเครื่องจำลอง flash memory ตอบ EF 40 14

## รันดู

```
just prove 18          # build แล้วทดสอบในเครื่องจำลอง
just run 18         # เห็นผลใน Terminal หยุดด้วย Ctrl-A แล้ว X
```

## To do

- [ ] แสดงค่าจาก sensor บนจอ

---

[← 17 System call](17-system-call.md) · [สารบัญ](README.md) · [19 USB →](19-usb.md)

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) และ [course/lessons](https://github.com/nat-build-with-oracle/egg-os/tree/main/course/lessons) แก้ที่นั่นครับ</sub>
