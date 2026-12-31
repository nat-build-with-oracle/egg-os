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

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) แก้ที่นั่นครับ</sub>
