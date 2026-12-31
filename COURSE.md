# สร้าง Operating System ของตัวเอง

แบบ text: `just page` เลขบท

![หลักสูตรทั้ง 20 บทในภาพเดียว: 5 loop วางซ้ายไปขวา แต่ละบทเป็นหนึ่งแถบ](pictures/course.jpg)

Raspberry Pi 3 A+ · AArch64 · C และ assembly

**Make it work ก่อน:** ทุก loop จบด้วย OS ที่ใช้งานได้จริง loop ถัดไปเพิ่มส่วนใหม่ และลงรายละเอียดที่ยากขึ้น

ทดลองบน QEMU (`-M raspi3ap`) ก่อน แล้วรันบนบอร์ดจริงท้ายทุก loop · ทุกบทมีโปรแกรมเล็กที่รันได้จริงใน [programs](programs/README.md)

| Loop | บท | จบแล้วได้ |
|---|---|---|
| 1 Make it work | 1 ถึง 7 | OS v1: boot แล้วพิมพ์คำสั่งได้ เห็นผลบนจอ |
| 2 File system | 8 ถึง 10 | OS v2: บันทึกข้อมูลได้ และยังอยู่หลังปิดเครื่อง |
| 3 Bootloader | 11 ถึง 13 | OS v3: เปลี่ยน kernel ได้จากไฟล์ และกลับไปใช้ตัวเดิมได้ |
| 4 Kernel ขั้นลึก | 14 ถึง 17 | OS v4: หลายโปรแกรมทำงานพร้อมกัน |
| 5 Bus และอุปกรณ์ | 18 ถึง 20 | OS v5: ต่อ USB keyboard กับบอร์ดโดยตรง และโหลด kernel ผ่าน LAN |

## Loop 1 Make it work

ท้าย loop ได้ OS v1: boot แล้วพิมพ์คำสั่งได้ เห็นผลบนจอ

```
        ลำดับ                  Overview
                                Technical

        power on
          │
          ▼
    1   Kernel                โปรแกรมแรกที่เราเขียนเอง
          │                     _start ที่ 0x80000, sp, main()
          ▼
    2   GPIO register         สั่งไฟบนบอร์ดให้ติดและดับ
          │                     GPFSEL2, GPSET0, GPCLR0
          ▼
    3   Bus                   ส่งข้อความออกไปที่คอมพิวเตอร์
          │                     GPIO 14, 15 เป็น ALT0, UART DR
          ▼
    4   Framebuffer           ได้ภาพบนจอ
          │                     mailbox channel 8, base, pitch
          ▼
    5   Text console          print ตัวอักษรบนจอ
          │                     glyph 8 x 8, cursor, scroll
          ▼
 ┌────► prompt >
 │        │
 │        ▼
 │  6   Keyboard              พิมพ์แล้วเห็นบนจอ
 │        │                     UART RXFE, DR, line buffer
 │        ▼
 │  7   Shell                 พิมพ์คำสั่งแล้ว OS ทำตาม
 │        │                     parser, command table, print ผล
 └────────┘
```

### บทที่ 1 Kernel

**Overview**

Kernel คือโปรแกรมแรกที่ CPU รันหลังจาก firmware และเป็นโปรแกรมที่สั่ง hardware ทั้งหมด  
Kernel ที่เล็กที่สุดมี 1 คำสั่ง ขนาด 4 byte บทต่อไปเพิ่มความสามารถทีละส่วนใน kernel ตัวเดิม

- [ ] 1.1 Firmware: โหลด kernel8.img จาก SD card ไปที่ 0x80000
- [ ] 1.2 _start: คำสั่งแรกของ kernel, เลือก core 0, ตั้ง sp, ล้าง .bss
- [ ] 1.3 main(): เตรียม hardware ทีละส่วน
- [ ] 1.4 Main loop: input, process, output วนซ้ำ ไม่ return

**Technical**

```
          power on
              │
              ▼
          firmware                1.1 Firmware
              │                       โหลด kernel8.img ไปที่ 0x80000
              │                       QEMU ใช้ address นี้เอง
              │                       บอร์ดจริงต้องสั่งใน config.txt:
              │                       kernel_address=0x80000
              ▼
           _start                 1.2 _start
              │                       core 0 ทำงานต่อ, core 1-3 รอ
              │                       sp = 0x80000, .bss = 0
              ▼
           main()                 1.3 main()
              │                       เตรียม hardware ทีละส่วน
              │                       (บทที่ 2 ถึง 5)
  ┌──────────►│
  │           ▼
  │         input                 1.4 Main loop
  │           │                       รับตัวอักษร (บทที่ 6)
  │           ▼
  │        process                    ทำตามคำสั่ง (บทที่ 7)
  │           │
  │           ▼
  │        output                     แสดงบนจอ (บทที่ 5)
  └───────────┘
```

**Code**

- 1.1 [link.ld:3](programs/link.ld#L3)

  ```
  . = 0x80000;
  .text : { KEEP(*(.text.start)) *(.text*) }
  ```

  `0x80000` คือ address ที่ linker ใช้คำนวณทุก address ใน kernel จึงต้องตรงกับที่ firmware วางไฟล์จริง `.text.start` อยู่ก่อนส่วนอื่น คำสั่งแรกของไฟล์จึงเป็น _start

- 1.2 [start.S:4](programs/start.S#L4)

  ```
  _start:
      mrs  x0, mpidr_el1
      and  x0, x0, #3
      cbnz x0, wait
      …
      ldr  x0, =_start
      mov  sp, x0
      …
      str  xzr, [x0], #8
      …
      bl   main
  ```

  `mpidr_el1` บอกหมายเลข core ถ้าไม่ใช่ 0 ไปรอที่ `wait` core 0 ตั้ง `sp` ไว้ใต้ kernel แล้วเขียน 0 ลง .bss ทีละ 8 byte ด้วย `xzr` จากนั้นจึงเรียก `main` ภาษา C

- 1.3 [07-shell.c:13](programs/07-shell.c#L13)

  ```
  void main(void) {
      uart_on();
      screen_on();
      print("OS v1\n");
      shell(table);
  }
  ```

  เปิด hardware ทีละส่วนตามลำดับ: `uart_on` (บทที่ 3) แล้ว `screen_on` (บทที่ 4) หลังจากนั้นจึง `print` ได้ ส่วน `shell` ไม่ return

- 1.4 [shell.h:18](programs/shell.h#L18)

  ```
  for (;;) {
      print("> ");
      read_line(line, sizeof line);
      run(line);
  }
  ```

  `for (;;)` วนไม่สิ้นสุด: `read_line` คือ input `run` คือ process กับ output kernel จึงไม่จบการทำงาน

**To do**

- [ ] รัน kernel ที่มี 1 คำสั่ง (b .) บน QEMU แล้วตรวจว่า pc = 0x80000
- [ ] ตั้ง stack แล้วเรียก main() ภาษา C

### บทที่ 2 GPIO register

**Overview**

Register ของอุปกรณ์อยู่ที่ address คงที่ เขียนแต่ละ bit เพื่อสั่ง hardware  
บทนี้สั่ง GPIO 29 ซึ่งต่อกับไฟ ACT LED บนบอร์ด

- [ ] 2.1 Register: ขนาด 32 bit, base address และ offset
- [ ] 2.2 Function select: GPFSEL, 3 bit ต่อ 1 pin
- [ ] 2.3 Set และ clear: GPSET, GPCLR, 1 bit ต่อ 1 pin
- [ ] 2.4 Level: GPLEV อ่านระดับจริงของ pin

**Technical**

```
           GPIO 29                2.1 Register
              │                       ต่อกับ ACT LED ของ Pi 3 A+
              ▼                       GPIO base = 0x3F200000
     ┌─────────────────┐
     │ GPFSEL2   +0x08 │          2.2 Function select
     │ bit 29-27 = 001 │              000 = input, 001 = output
     └────────┬────────┘              100 = ALT0 (ใช้ในบทที่ 3)
              │
  ┌──────────►│
  │           ▼
  │  ┌─────────────────┐
  │  │ GPSET0    +0x1C │          2.3 Set
  │  │ bit 29 = 1      │              pin เป็น 3.3 V, LED ติด
  │  └────────┬────────┘
  │           ▼
  │  ┌─────────────────┐
  │  │ GPLEV0    +0x34 │          2.4 Level
  │  │ read bit 29     │              1.6 V ขึ้นไป อ่านเป็น 1
  │  └────────┬────────┘              0.9 V ลงมา อ่านเป็น 0
  │           ▼
  │         delay
  │           │
  │           ▼
  │  ┌─────────────────┐
  │  │ GPCLR0    +0x28 │          2.3 Clear
  │  │ bit 29 = 1      │              pin เป็น 0 V, LED ดับ
  │  └────────┬────────┘
  │           ▼
  │         delay
  └───────────┘
```

**Code**

- 2.1 [02-gpio.S:5](programs/02-gpio.S#L5)

  ```
  ldr  x0, =0x3F200000
  ldr  w1, [x0, #0x08]
  ```

  `x0` เก็บ base address ของ GPIO `#0x08` คือ offset ของ GPFSEL2 `w1` คือครึ่งล่าง 32 bit ของ x1 จึงอ่านได้พอดี 1 register ของอุปกรณ์

- 2.2 [02-gpio.S:7](programs/02-gpio.S#L7)

  ```
  bic  w1, w1, #(7 << 27)
  orr  w1, w1, #(1 << 27)
  str  w1, [x0, #0x08]
  ```

  pin 29 ใช้ bit 27 ถึง 29: `bic` ล้างทั้ง 3 bit แล้ว `orr` ใส่ 001 คือ output เราแก้จากค่าที่อ่านมา pin อื่นใน register เดียวกันจึงไม่เปลี่ยน

- 2.3 [02-gpio.S:10](programs/02-gpio.S#L10)

  ```
  mov  w2, #(1 << 29)
  …
  str  w2, [x0, #0x1C]
  …
  str  w2, [x0, #0x28]
  ```

  เขียน 1 ที่ bit 29 ของ GPSET0 (`#0x1C`) pin เป็น 3.3 V เขียนที่ GPCLR0 (`#0x28`) pin เป็น 0 V bit ที่เป็น 0 ไม่มีผล จึงไม่ต้องอ่านค่าเดิมก่อน

- 2.4 [02-gpio.S:13](programs/02-gpio.S#L13)

  ```
  high:
      ldr  w3, [x0, #0x34]
      tbz  w3, #29, high
  ```

  `tbz` ตรวจ bit 29 ของ GPLEV0 (`#0x34`) ถ้ายังเป็น 0 กลับไปอ่านใหม่ โปรแกรมไปต่อเมื่อระดับที่ pin เป็น 1 จริง

**To do**

- [ ] อ่าน GPLEV0 บน QEMU แล้วเห็น bit 29 เปลี่ยนเป็น 1 และ 0
- [ ] ทำให้ ACT LED กะพริบบนบอร์ดจริง

### บทที่ 3 Bus

**Overview**

Bus คือสายสัญญาณกับข้อกำหนดการรับส่งข้อมูลระหว่างอุปกรณ์  
บทนี้ใช้งานจริงเฉพาะ UART ส่วน SD อยู่ในบทที่ 8, I2C กับ SPI บทที่ 18 และ USB บทที่ 19

- [ ] 3.1 Memory-mapped I/O: CPU เข้าถึงอุปกรณ์ผ่าน address
- [ ] 3.2 ชนิดของ bus: UART, I2C, SPI, SD, USB
- [ ] 3.3 ALT function: ต่อ GPIO 14, 15 เข้ากับ UART
- [ ] 3.4 UART: ส่งตัวอักษรผ่าน PL011

**Technical**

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

**Code**

- 3.1 [pi.h:3](programs/pi.h#L3)

  ```
  #define REG(a) (*(volatile u32 *)(u64)(a))
  ```

  `REG(a)` คืออ่านหรือเขียน 32 bit ที่ address a `volatile` ห้าม compiler ตัดหรือสลับการอ่านเขียน เพราะค่าใน register เปลี่ยนเองได้

- 3.2 [pi.h:4](programs/pi.h#L4)

  ```
  enum {
      MAILBOX = 0x3F00B880, GPIO = 0x3F200000,
      UART = 0x3F201000, SPI = 0x3F204000, I2C = 0x3F804000,
      EMMC = 0x3F300000, USB = 0x3F980000
  };
  ```

  แต่ละ bus มี controller ของตัวเองใน chip: `UART`, `SPI`, `I2C`, `USB` ส่วน `EMMC` ใช้กับ SD card CPU สั่งทุกตัวด้วยวิธีเดียวกัน คืออ่านเขียน register ต่างกันที่ address

- 3.3 [uart.inc:4](programs/uart.inc#L4)

  ```
  ldr  w1, [x0, #0x04]
  bic  w1, w1, #(0x3F << 12)
  orr  w1, w1, #(4 << 12)
  orr  w1, w1, #(4 << 15)
  str  w1, [x0, #0x04]
  ```

  4 คือ 100 ในเลขฐานสอง: `#(4 << 12)` ตั้ง pin 14 เป็น ALT0 `#(4 << 15)` ตั้ง pin 15 เป็น ALT0 จากนั้นสอง pin นี้ต่อกับ UART ไม่ใช่ GPIO

- 3.4 [03-uart.S:11](programs/03-uart.S#L11)

  ```
  1:  ldr  w3, [x0, #0x18]
      tbnz w3, #5, 1b
      str  w2, [x0]
  ```

  `tbnz` ตรวจ bit 5 ของ FR (TXFF) เป็น 1 คือ FIFO เต็ม ให้อ่านใหม่ ว่างแล้ว `str` เขียนตัวอักษรลง DR ที่ offset 0 จากนั้น UART ส่งออกสาย TX เอง

**To do**

- [ ] ส่งตัวอักษร A ออก UART บน QEMU
- [ ] เขียน puts() แล้วพิมพ์ Hello

### บทที่ 4 Framebuffer

**Overview**

Framebuffer คือ memory ที่ถูกส่งไปแสดงบนจอตลอดเวลา เขียนค่าสีลงไปแล้วภาพเปลี่ยน

- [ ] 4.1 Mailbox: ส่ง request ให้ firmware
- [ ] 4.2 Framebuffer: base และ pitch ที่ firmware ตอบ
- [ ] 4.3 Pixel: คำนวณ address จาก x, y และลำดับสี
- [ ] 4.4 การวาด: จุด, สี่เหลี่ยม, เติมเต็มจอ

**Technical**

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

**Code**

- 4.1 [screen.h:26](programs/screen.h#L26)

  ```
  REG(MAILBOX + 0x20) = mine;
  while (answer != mine && micros() - begin < 1000000)
    if (!(REG(MAILBOX + 0x18) & 0x40000000)) answer = REG(MAILBOX);
  ```

  `mine` คือ address ของคำขอรวมกับ channel 8 ซึ่งใช้ 4 bit ล่างที่ว่างเพราะ align 16 byte เขียนที่ `MAILBOX + 0x20` แล้วรอ `answer` ที่เป็นของเรา ไม่เกิน 1 วินาที firmware เขียนคำตอบลงในคำขอเดิม

- 4.2 [screen.h:29](programs/screen.h#L29)

  ```
  base = ask[23] & 0x3FFFFFFF;
  pitch = ask[28];
  ```

  firmware ตอบเป็น bus address `0x3FFFFFFF` ตัด 2 bit บนออก ได้ address ที่ CPU ใช้ `pitch` คือจำนวน byte ต่อแถว ในเครื่องจำลองได้ 2560

- 4.3 [screen.h:10](programs/screen.h#L10)

  ```
  0x48006, 4, 0, 0,
  …
  REG(base + j * pitch + i * 4) = colour;
  ```

  แถว `j` อยู่ห่างจาก base เท่ากับ `j * pitch` byte pixel ที่ `i` ห่างไปอีก `i * 4` byte ส่วน tag `0x48006` กำหนดลำดับสี ค่าสีจึงเขียนเป็น 0xRRGGBB ได้

- 4.4 [screen.h:16](programs/screen.h#L16)

  ```
  static void box(u32 x, u32 y, u32 w, u32 h, u32 colour) {
      for (u32 j = y; j < y + h; j++)
          for (u32 i = x; i < x + w; i++)
              REG(base + j * pitch + i * 4) = colour;
  }
  ```

  loop `j` คือแถว loop `i` คือ pixel ในแถว สี่เหลี่ยมและการเติมเต็มจอใช้ function เดียวกัน ต่างกันที่ `w` กับ `h`

**To do**

- [ ] เติมสีเต็มจอ 640 x 480
- [ ] วาดสี่เหลี่ยมกลางจอ

### บทที่ 5 Text console

**Overview**

ตัวอักษรบนจอคือ bitmap ที่ kernel วาดลง framebuffer ทีละ pixel

- [ ] 5.1 Glyph: bitmap 8 x 8 เก็บใน 8 byte
- [ ] 5.2 draw_char: แปลงแต่ละ bit เป็น pixel
- [ ] 5.3 Cursor: ตำแหน่งตัวอักษรถัดไป และการขึ้นบรรทัดใหม่
- [ ] 5.4 Scroll: เลื่อนทุกแถวขึ้นเมื่อเต็มจอ

**Technical**

```
             'H'                  5.1 Glyph
              │                       1 byte = 1 แถว
              ▼                       bit 0 = pixel ซ้ายสุด
    0x33  ##..##..
    0x33  ##..##..
    0x33  ##..##..
    0x3F  ######..
    0x33  ##..##..
    0x33  ##..##..
    0x33  ##..##..
    0x00  ........
              │
              ▼
          draw_char               5.2 draw_char
              │                       ตรวจทีละ bit จากซ้ายไปขวา
        ┌─────┴─────┐
        ▼           ▼
     bit = 1     bit = 0              1 = สีตัวอักษร, 0 = สีพื้นหลัง
        │           │
        └─────┬─────┘
              ▼
         column + 1               5.3 Cursor
              │                       640 / 8 = 80 ตัวอักษรต่อแถว
              │                       ครบแถว: column = 0, row + 1
              ▼
          row = 60                5.4 Scroll
              │                       480 / 8 = 60 แถว คือเต็มจอ
              ▼
         rows up 1                    copy แถว 1-59 ไปที่แถว 0-58
                                      แล้วล้างแถว 59
```

**Code**

- 5.1 [font.h:3](programs/font.h#L3)

  ```
  static const u8 font[95][8] = {
  …
  { 0x33, 0x33, 0x33, 0x3F, 0x33, 0x33, 0x33, 0x00 },   // H
  ```

  95 ตัวอักษร ตัวละ 8 byte 1 byte คือ 1 แถว bit 0 คือ pixel ซ้ายสุด: `0x33` คือ 2 เส้นตั้งของ H และ `0x3F` คือเส้นขวาง

- 5.2 [screen.h:39](programs/screen.h#L39)

  ```
  const u8 *glyph = font[c - ' '];
  for (u32 y = 0; y < 8; y++)
      for (u32 x = 0; x < 8; x++)
          REG(base + (row * 8 + y) * pitch
              + (column * 8 + x) * 4)
              = glyph[y] >> x & 1 ? INK : GROUND;
  ```

  `glyph[y] >> x & 1` คือ bit ของ pixel นั้น: 1 เขียนสีตัวอักษร `INK` 0 เขียนสีพื้น `GROUND` ครบ 64 pixel ได้ 1 ตัวอักษร

- 5.3 [screen.h:52](programs/screen.h#L52)

  ```
  if (c == '\n' || column == COLUMNS) { column = 0; row++; }
  …
  if (c >= ' ' && c <= '~') draw_char(c, column++, row);
  ```

  `column` กับ `row` คือตำแหน่ง cursor วาดแล้ว `column++` เจอ '\n' หรือครบ 80 ตัวอักษร จึงไป column 0 ของแถวถัดไป

- 5.4 [screen.h:45](programs/screen.h#L45)

  ```
  u64 end = base + (HEIGHT - 8) * pitch;
  for (u64 a = base; a < end; a += 4)
      REG(a) = REG(a + 8 * pitch);
  box(0, HEIGHT - 8, WIDTH, 8, GROUND);
  ```

  `8 * pitch` คือจำนวน byte ของตัวอักษร 1 แถว ทุก pixel ถูก copy ขึ้นไป 1 แถว แล้ว `box` ล้างแถวล่างสุด

**To do**

- [ ] แสดงชื่อตัวเองบนจอ
- [ ] พิมพ์ 100 บรรทัดแล้วจอ scroll ถูกต้อง

### บทที่ 6 Keyboard

**Overview**

Loop 1 ใช้ keyboard ของคอมพิวเตอร์ ส่งตัวอักษรเข้าบอร์ดทาง UART  
`06-keyboard.S` ทำข้อ 6.1 ถึง 6.3 และส่งตัวอักษรกลับทาง UART ส่วนจอกับ line buffer อยู่ใน `07-shell.c`  
USB keyboard อยู่ในบทที่ 19 เพราะต้องมี USB driver ก่อน

- [ ] 6.1 UART RX: ตัวอักษรเข้าทาง GPIO 15 แล้วเก็บใน RX FIFO
- [ ] 6.2 Polling: ตรวจ RXFE จนมีข้อมูล แล้วอ่าน DR
- [ ] 6.3 Echo: ส่งตัวอักษรที่รับได้กลับไปให้คนพิมพ์เห็น
- [ ] 6.4 Line buffer: เก็บทั้งบรรทัด, backspace, Enter

**Technical**

```
          keyboard                6.1 UART RX
              │                       คอมพิวเตอร์ส่งตัวอักษรเข้า GPIO 15
              ▼
     ┌─────────────────┐
     │ RX FIFO         │              เก็บได้ 16 ตัวอักษร
     └────────┬────────┘              เต็มแล้วตัวถัดไปหาย (overrun)
              │
  ┌──────────►│
  │           ▼
  │        read FR                6.2 Polling
  │           │                       RXFE = 1 คือยังไม่มีข้อมูล
  └── 1 ─── RXFE
              │ 0
              ▼
           read DR                    ได้ตัวอักษร 1 ตัว
              │
              ▼
            print                 6.3 Echo
              │                       วาดตัวอักษรบนจอ (บทที่ 5)
              ▼
     ┌─────────────────┐
     │ h e l p         │          6.4 Line buffer
     └────────┬────────┘              backspace ลบ 1 ตัว
              │ Enter                 Enter ส่งทั้งบรรทัดให้บทที่ 7
              ▼
           "help"
```

**Code**

- 6.1 [uart.inc:30](programs/uart.inc#L30)

  ```
  mov  w1, #0x70
  str  w1, [x0, #0x2C]
  mov  w1, #0x301
  str  w1, [x0, #0x30]
  ```

  `#0x70` เขียนลง LCRH: ข้อมูล 8 bit และเปิด FIFO `#0x301` เขียนลง CR: เปิด UART ทั้งส่งและรับ จากนั้นตัวอักษรที่เข้ามาถูกเก็บใน RX FIFO เอง

- 6.2 [line.h:2](programs/line.h#L2)

  ```
  static char key(void) {
      while (REG(UART + 0x18) & 1 << 4) {}
      return REG(UART);
  }
  ```

  `1 << 4` คือ RXFE ใน FR เป็น 1 เมื่อ FIFO ว่าง จึงวนรอ พอเป็น 0 `return REG(UART)` อ่าน DR ได้ตัวอักษรที่มาก่อนออกมา 1 ตัว

- 6.3 [line.h:12](programs/line.h#L12)

  ```
  { line[n++] = c; print_char(c); }
  ```

  เก็บตัวอักษรลง `line` แล้ว `print_char` วาดบนจอทันที สิ่งที่เห็นบนจอจึงมาจาก kernel ไม่ใช่จาก terminal ของคอมพิวเตอร์

- 6.4 [line.h:10](programs/line.h#L10)

  ```
  if (c == '\r' || c == '\n') break;
  if (c == 127 || c == '\b') { if (n) { n--; print("\b"); } }
  …
  line[n] = 0;
  ```

  Enter ออกจาก loop backspace (`127`) ลด n ลง 1 ด้วย `n--` และลบบนจอ ปิดท้ายด้วย 0 เพื่อบอกจุดจบของข้อความ

**To do**

- [ ] `just run 6` พิมพ์บน keyboard แล้วเห็นตัวอักษรใน terminal
- [ ] `just screen 7` แก้ข้อความด้วย backspace ได้

### บทที่ 7 Shell

**Overview**

รวมทุกส่วนเป็น OS v1: boot, รับคำสั่ง, ทำงาน, แสดงผล แล้วรอคำสั่งถัดไป

- [ ] 7.1 Prompt: แสดง > แล้วรอ 1 บรรทัด
- [ ] 7.2 Parser: แยก command กับ argument
- [ ] 7.3 Command table: ชื่อ command คู่กับ function
- [ ] 7.4 บอร์ดจริง: SD card, จอ HDMI และสาย USB-UART

**Technical**

```
             boot                     บทที่ 1 ถึง 5
              │
  ┌──────────►│
  │           ▼
  │       prompt >                7.1 Prompt
  │           │                       รอรับ 1 บรรทัด (บทที่ 6)
  │           ▼
  │       "echo hi"               7.2 Parser
  │           │                       แยกที่ช่องว่าง
  │      ┌────┴────┐
  │      ▼         ▼
  │     echo       hi                 command, argument
  │      │         │
  │      └────┬────┘
  │           ▼
  │  ┌─────────────────┐
  │  │ help            │          7.3 Command table
  │  │ clear           │              ชื่อ command คู่กับ function
  │  │ echo            │
  │  └────────┬────────┘
  │           ▼
  │        print hi                   ผลขึ้นบนจอ
  └───────────┘

            QEMU                  7.4 บอร์ดจริง
              │                       ผ่านบน QEMU ก่อน
              ▼
           SD card                    firmware, config.txt, kernel8.img
              │
              ▼
      Raspberry Pi 3 A+               จอ HDMI, สาย USB-UART 3.3 V
```

**Code**

- 7.1 [shell.h:16](programs/shell.h#L16)

  ```
  static char line[COLUMNS];
  commands = known;
  for (;;) { print("> "); read_line(line, sizeof line);
             run(line); }
  ```

  `print` แสดง prompt แล้ว `read_line` ไม่ return จนกว่าจะกด Enter ความยาวไม่เกิน 1 แถวของจอ (`COLUMNS`)

- 7.2 [shell.h:8](programs/shell.h#L8)

  ```
  char *argument = line;
  while (*argument && *argument != ' ') argument++;
  if (*argument) *argument++ = 0;
  ```

  เลื่อน `argument` จนเจอช่องว่าง แล้วเขียน 0 ทับ "echo hi" จึงกลายเป็น 2 ข้อความใน memory เดิม: `line` คือ command `argument` คือส่วนที่เหลือ

- 7.3 [07-shell.c:7](programs/07-shell.c#L7)

  ```
  static const struct command table[] = {
      { "help", help },
      { "clear", clear_screen },
      { "echo", echo },
      { 0 } };
  ```

  แต่ละแถวคือชื่อกับ address ของ function run() ใน shell.h เทียบชื่อทีละแถว ตรงแล้วเรียก function นั้น เพิ่ม command ใหม่คือเพิ่ม 1 แถว

- 7.4 [config.txt:2](programs/config.txt#L2)

  ```
  arm_64bit=1
  kernel=kernel8.img
  kernel_address=0x80000
  ```

  QEMU ไม่ใช้ไฟล์นี้ บนบอร์ดจริง firmware อ่านจาก SD card ก่อนโหลด kernel คำสั่ง just card 7 เตรียมไฟล์ทั้งหมดของการ์ดให้ การ์ดชุดนี้ยังไม่ได้ลองบนบอร์ดจริง

**To do**

- [ ] ใช้ help, clear, echo ได้บน QEMU
- [ ] boot บน Raspberry Pi 3 A+ แล้วใช้คำสั่งเดียวกันได้

## Loop 2 File system

ท้าย loop ได้ OS v2: บันทึกข้อมูลได้ และยังอยู่หลังปิดเครื่อง

```
        ลำดับ                  Overview
                                Technical

         OS v1
          │
          ▼
    8   SD card               อ่านและเขียนข้อมูลบน card
          │                     block 512 byte, CMD17, CMD24
          ▼
    9   FAT32                 หาไฟล์จากชื่อ
          │                     MBR, directory entry, cluster chain
          ▼
 ┌────► prompt >
 │        │
 │        ▼
 │ 10   File command          บันทึกข้อความ ปิดเครื่อง แล้วเปิดอ่านได้
 │        │                     ls, cat, write
 └────────┘
```

### บทที่ 8 SD card

**Overview**

SD card อ่านและเขียนเป็น block ขนาด 512 byte

- [ ] 8.1 Initialize: CMD0, CMD8, ACMD41 และการเลือก card
- [ ] 8.2 Read block: CMD17
- [ ] 8.3 Write block: CMD24

**Technical**

```
         GPIO 48-53               8.1 Initialize
              │                       ALT3 = EMMC controller
              ▼                       ที่ 0x3F300000
            CMD0                      reset card
              │
              ▼
            CMD8                      ตรวจแรงดันที่ card รองรับ
              │
  ┌──────────►│
  │           ▼
  │        ACMD41                     ถาม card ว่าพร้อมหรือยัง
  │           │
  └── 0 ─── ready
              │ 1
              ▼
      CMD2, CMD3, CMD7                อ่าน ID, รับหมายเลข RCA, เลือก card
              │
        ┌─────┴─────┐
        ▼           ▼
      CMD17       CMD24           8.2 Read block
        │           │             8.3 Write block
        ▼           ▼                 argument = หมายเลข block
       read       write               1 block = 512 byte
       DATA       DATA                128 ครั้ง ครั้งละ 4 byte
```

**Code**

- 8.1 [sd.h:53](programs/sd.h#L53)

  ```
  command(0x00000000, 0);
  volt = command(0x08020000, 0x1AA);
  do {
      command(0x37020000, 0);
      r = command(0x29020000, 0x40FF8000);
  } while (!(r >> 31));
  …
  r = command(0x03020000, 0) & 0xFFFF0000;
  rca = r; command(0x07030000, r);
  ```

  byte บนสุดคือหมายเลข command: `0x08020000` คือ CMD8 `0x29020000` คือ ACMD41 วนจน bit 31 ของคำตอบเป็น 1 คือ card พร้อม แล้ว CMD3 ให้ RCA และ CMD7 เลือก card

- 8.2 [sd.h:68](programs/sd.h#L68)

  ```
  command(0x11220010, block * unit);
  if (!comes(0x20)) return 0;
  for (int i = 0; i < 128; i++) w[i] = DATA;
  return comes(2);
  ```

  `0x11220010` คือ CMD17 argument คือ block ที่ต้องการ `comes` รอ bit ที่บอก ไม่เกิน 1 วินาที และตอบ 0 ถ้าเกิด error `0x20` คือข้อมูลมาแล้ว จากนั้นอ่าน `DATA` 128 ครั้ง ครั้งละ 4 byte `comes(2)` คือรับครบและ checksum ถูก

- 8.3 [sd.h:75](programs/sd.h#L75)

  ```
  command(0x18220000, block * unit);
  if (!comes(0x10)) return 0;
  for (int i = 0; i < 128; i++) DATA = w[i];
  if (!comes(2)) return 0;
  ```

  `0x18220000` คือ CMD24 ข้อมูลไปทางตรงข้าม: CPU เขียน `DATA` 128 ครั้ง แล้วรอ `comes(2)` คือ card ไม่ยุ่งแล้ว จากนั้นโค้ดถามสถานะด้วย CMD13 ว่าเก็บได้จริงไหม

**To do**

- [ ] อ่าน block 0 แล้วแสดงเป็น hex บนจอ

### บทที่ 9 FAT32

**Overview**

FAT32 จัด block เป็นไฟล์และ directory เปิดบน Mac ได้ด้วย

- [ ] 9.1 Partition table: MBR ใน block 0
- [ ] 9.2 Boot sector: ขนาด cluster และตำแหน่งของ FAT
- [ ] 9.3 Directory entry: ชื่อไฟล์, ขนาด และ cluster แรก
- [ ] 9.4 Cluster chain: หา cluster ถัดไปจาก FAT

**Technical**

```
     ┌─────────────────┐
     │ block 0 = MBR   │          9.1 Partition table
     │ partition 1     │              อยู่ที่ byte 446 ยาว 16 byte
     │ 55 AA           │              บอก block แรกของ partition
     └────────┬────────┘
              ▼
     ┌─────────────────┐
     │ boot sector     │          9.2 Boot sector
     │ cluster size    │              จำนวน block ต่อ 1 cluster
     │ FAT start       │              ตำแหน่งของ FAT
     │ root cluster    │              cluster แรกของ root directory
     └────────┬────────┘
              ▼
     ┌─────────────────┐
     │ LONG.TXT        │          9.3 Directory entry
     │ cluster 6       │              32 byte ต่อ 1 entry
     │ size 6000       │              ชื่อ, cluster แรก, ขนาด
     └────────┬────────┘
              ▼
          cluster 6               9.4 Cluster chain
              │                       4096 byte แรก
              │                       FAT[6] = 7 คือไปต่อที่ cluster 7
              ▼
          cluster 7                   1904 byte ที่เหลือ
              │                       FAT[7] = 0x0FFFFFFF คือจบไฟล์
              ▼
             end
```

**Code**

- 9.1 [fat.h:12](programs/fat.h#L12)

  ```
  sd_read(at = 0, shelf);
  disk.first = four(shelf + 446 + 8);
  if (two(shelf + 510) != 0xAA55 || !disk.first) return 0;
  ```

  partition 1 อยู่ที่ byte `446` ของ block 0 ถัดไป 8 byte คือหมายเลข block แรกของมัน `0xAA55` คือ 55 AA ที่ท้าย block ถ้าไม่มีก็ไม่ใช่ MBR

- 9.2 [fat.h:16](programs/fat.h#L16)

  ```
  disk.per = shelf[13];
  disk.fat = disk.first + two(shelf + 14);
  disk.fats = shelf[16];
  disk.length = four(shelf + 36);
  disk.data = disk.fat + disk.fats * disk.length;
  disk.root = four(shelf + 44);
  ```

  `shelf[13]` คือจำนวน block ต่อ cluster `disk.fat` คือ block แรกของ FAT ข้อมูลเริ่มหลัง FAT ทุกชุด (`disk.data`) และ `disk.root` คือ cluster แรกของ root directory

- 9.3 [fat.h:3](programs/fat.h#L3)

  ```
  struct entry { char name[11]; u8 kind, other[8];
      u16 high, time, date, low; u32 size; };
  ```

  โครงนี้ยาว 32 byte เท่ากับ 1 entry จึงใช้อ่านข้อมูลใน block ได้โดยตรง `name` คือชื่อ 8 + 3 ตัวอักษร `high` กับ `low` รวมกันเป็น cluster แรก `size` คือขนาดเป็น byte

- 9.4 [fat.h:31](programs/fat.h#L31)

  ```
  u32 block = disk.fat + cluster / 128;
  if (block != held) sd_read(held = block, part);
  return &part[cluster % 128];
  …
  static u32 next(u32 cluster) {
      return *link(cluster) & 0x0FFFFFFF; }
  ```

  FAT คือ array ของเลข 4 byte ช่องที่ cluster เก็บหมายเลข cluster ถัดไป 1 block มี 128 ช่อง: `cluster / 128` หา block `cluster % 128` หาช่อง ค่าตั้งแต่ 0x0FFFFFF8 คือจบไฟล์

**To do**

- [ ] แสดงรายชื่อไฟล์ใน root directory
- [ ] อ่านไฟล์ที่ยาวกว่า 1 cluster ได้ครบ

### บทที่ 10 File command

**Overview**

เพิ่มคำสั่งเกี่ยวกับไฟล์ใน shell

- [ ] 10.1 ls: แสดงชื่อและขนาดไฟล์
- [ ] 10.2 cat: อ่านไฟล์แล้ว print
- [ ] 10.3 write: สร้างไฟล์, จอง cluster, update FAT

**Technical**

```
          prompt >
              │
     ┌────────┼────────┐
     ▼        ▼        ▼
    ls       cat     write        10.1 ls
     │        │        │              อ่าน directory, print ชื่อกับขนาด
     │        │        │          10.2 cat
     │        │        │              ตาม cluster chain, print ข้อมูล
     │        │        │          10.3 write
     │        │        │              หา cluster ว่าง, เขียนข้อมูล
     │        │        │              แล้ว update FAT กับ directory
     └────────┼────────┘
              ▼
            FAT32                     บทที่ 9
              │
              ▼
           SD card                    บทที่ 8
              │
              ▼
          power off
              │
              ▼
          power on
              │
              ▼
        cat note.txt                  ข้อความยังอยู่
```

**Code**

- 10.1 [10-files.c:9](programs/10-files.c#L9)

  ```
  if (!is_file(e)) return 0;
  for (int i = 0; i < 11; i++) print_char(e->name[i]);
  print(" "); print_number(e->size); print("\n");
  …
  static void ls(char *_) { look(show, 0); }
  ```

  `look` อ่าน root directory ทีละ entry แล้วเรียก `show` ทุกครั้ง `is_file` ข้าม entry ที่ว่าง ถูกลบ หรือเป็น directory ที่เหลือ print ชื่อกับขนาด

- 10.2 [10-files.c:18](programs/10-files.c#L18)

  ```
  struct entry *e = find(name);
  …
  file_read(e, text);
  text[e->size] = 0;
  print(text);
  ```

  `find` แปลง note.txt เป็น NOTE TXT แล้วหา entry `file_read` อ่านตาม cluster chain จนครบ `e->size` byte จากนั้น `print` ทั้งไฟล์

- 10.3 [fat.h:93](programs/fat.h#L93)

  ```
  do if (++c > disk.last) return 0; while (next(c));
  join(c, 0x0FFFFFFF);
  if (now) join(now, c); else first = c;
  …
  e->high = first >> 16; e->low = first; e->size = size;
  sd_write(at, shelf);
  ```

  `next(c)` เป็น 0 คือ cluster ว่าง `join` จองใน FAT แล้วต่อกับ cluster ก่อนหน้า directory entry เขียนเป็นอย่างสุดท้าย ไฟดับก่อนถึงบรรทัดนั้น ไฟล์เดิมยังอยู่ครบ

**To do**

- [ ] บันทึกข้อความ ปิดเครื่อง เปิดใหม่ แล้วอ่านกลับได้
- [ ] เปิดไฟล์เดียวกันบน Mac ได้

## Loop 3 Bootloader

ท้าย loop ได้ OS v3: เปลี่ยน kernel ได้จากไฟล์ และกลับไปใช้ตัวเดิมได้

```
        ลำดับ                  Overview
                                Technical

         OS v2
          │
          ▼
   11   Boot sequence         รู้ว่าโปรแกรมใดรันก่อน kernel
          │                     boot ROM, bootcode.bin, start.elf
          ▼
 ┌────► reset
 │        │
 │        ▼
 │ 12   Bootloader            โหลด kernel จากไฟล์
 │        │                     FAT32, checksum, jump
 │        ▼
 │ 13   Boot menu             เลือก kernel และกลับไปใช้ตัวเดิมได้
 │        │                     kernel A กับ B, watchdog
 │        ▼
 │      kernel                kernel ค้าง: watchdog สั่ง reset
 └────────┘
```

### บทที่ 11 Boot sequence

**Overview**

ศึกษาทุกโปรแกรมที่รันก่อน kernel ตั้งแต่เปิดเครื่อง

- [ ] 11.1 Boot ROM: โปรแกรมใน chip อ่าน bootcode.bin
- [ ] 11.2 start.elf: อ่าน config.txt แล้วโหลด kernel
- [ ] 11.3 Exception level: ระดับสิทธิ์ของ CPU ตอนเริ่ม kernel

**Technical**

```
          power on
              │
              ▼
          boot ROM                11.1 Boot ROM
              │                       อยู่ใน chip แก้ไขไม่ได้
              │                       รันบน GPU, ARM ยังไม่ทำงาน
              ▼
        bootcode.bin                  รันใน cache 128 KB แล้วเปิดใช้ RAM
              │
              ▼
          start.elf               11.2 start.elf
              │                       อ่าน config.txt:
              │                       arm_64bit=1
              │                       kernel=kernel8.img
              │                       kernel_address=0x80000
              ▼
           armstub                    โปรแกรมแรกบน ARM เริ่มที่ EL3
              │                       ลงมาที่ EL2, core 1-3 รอ
              ▼
           _start                 11.3 Exception level
              │                       EL3 firmware, EL2 hypervisor
              │                       EL1 kernel, EL0 user program
              ▼
       CurrentEL = EL2                kernel ของเราเริ่มที่ EL2
```

**Code**

- 11.1 [pi.py:701](programs/pi.py#L701)

  ```
  FIRMWARE = ["bootcode.bin", "start.elf", "fixup.dat",
              "LICENCE.broadcom"]
  ```

  boot ROM แก้ไขไม่ได้ เรากำหนดได้แค่ไฟล์ที่มันหา: `bootcode.bin` ใน partition แรกที่เป็น FAT32 แล้ว bootcode.bin หา `start.elf` ต่อ คำสั่ง just card นำไฟล์เหล่านี้จาก Raspberry Pi มาใส่ให้

- 11.2 [config.txt:2](programs/config.txt#L2)

  ```
  arm_64bit=1
  kernel=kernel8.img
  kernel_address=0x80000
  ```

  start.elf อ่านไฟล์นี้: `arm_64bit=1` เริ่ม ARM แบบ 64 bit โหลด `kernel8.img` ไปที่ `0x80000` ถ้าไม่มีบรรทัดสุดท้าย firmware วาง kernel 64 bit ที่ 0x200000

- 11.3 [11-level.c:7](programs/11-level.c#L7)

  ```
  __asm__("mrs %0, CurrentEL" : "=r"(level));
  __asm__("adr %0, _start" : "=r"(first));
  …
  say("EL"); hex(level >> 2, 1);
  ```

  `CurrentEL` เก็บระดับไว้ที่ bit 2-3 จึงเลื่อนขวา 2 ตำแหน่ง `adr` ให้ address ที่โปรแกรมอยู่จริง ในเครื่องจำลองได้ EL2 และ 0x80000

**To do**

- [ ] print ค่า CurrentEL และ address ของ _start บนบอร์ดจริง

### บทที่ 12 Bootloader

**Overview**

Bootloader คือโปรแกรมที่วาง kernel ลง RAM ตรวจความถูกต้อง แล้ว jump ไป โปรแกรมของบทนี้พก kernel มาในตัว ส่วนการอ่านจาก SD card และตรวจ checksum อยู่ในโปรแกรมของบทที่ 13

- [ ] 12.1 Relocation: ย้าย bootloader ออกจาก 0x80000
- [ ] 12.2 Load: อ่าน kernel จาก FAT32 ของ Loop 2
- [ ] 12.3 Check: ตรวจขนาดและ checksum
- [ ] 12.4 Jump: จัดการ cache แล้ว branch ไปที่ kernel

**Technical**

```
     ┌─────────────────┐
     │ 0x80000         │          12.1 Relocation
     │ bootloader      │              kernel ต้องใช้ address นี้
     └────────┬────────┘              bootloader จึง copy ตัวเอง
              ▼
     ┌─────────────────┐
     │ 0x1000000       │              แล้ว jump ไปทำงานต่อที่นี่
     │ bootloader copy │
     └────────┬────────┘
              ▼
        read kernel               12.2 Load
              │                       อ่านไฟล์จาก FAT32 (Loop 2)
              │                       เขียนลงที่ 0x80000
              ▼
          checksum                12.3 Check
              │                       เทียบกับค่าที่มากับไฟล์
        ┌─────┴─────┐
        ▼           ▼
      same        wrong               wrong: แสดง error ไม่ jump
        │
        └─────┐
              ▼
          ic iallu                12.4 Jump
              │                       ล้าง instruction cache
              ▼
            br x1                     x1 = 0x80000, kernel เริ่มทำงาน
```

**Code**

- 12.1 [12-bootloader.S:15](programs/12-bootloader.S#L15)

  ```
  adr  x0, _start
  mov  x1, #0x1000000
  adr  x2, end
  copy
  …
  add  x1, x1, x4
  br   x1
  ```

  `copy` ย้ายทั้งโปรแกรมจาก 0x80000 ไป `#0x1000000` ทีละ 8 byte แล้ว `br` ไปที่คำสั่งถัดไปในสำเนาใหม่ จากนั้น 0x80000 จึงว่างให้ kernel

- 12.2 [boot.h:12](programs/boot.h#L12)

  ```
  struct entry *e = find(name);
  if (!e) return "not on the card";
  u32 size = e->size;
  if (size < 8 || size > HOME - KERNEL - 0x10000)
      return "wrong size";
  file_read(e, (void *)KERNEL);
  ```

  ตรวจขนาดก่อนอ่าน: ไฟล์ต้องไม่ยาวจนทับ bootloader ที่ `HOME` แล้ว `file_read` จาก Loop 2 เขียนไฟล์ลงที่ `KERNEL` คือ 0x80000 โดยตรง

- 12.3 [boot.h:17](programs/boot.h#L17)

  ```
  size -= 4;
  if (crc32((u8 *)KERNEL, size) != four((u8 *)KERNEL + size))
      return "wrong sum";
  ```

  4 byte ท้ายไฟล์คือ CRC-32 ที่คำนวณมาจากคอมพิวเตอร์ `crc32` คำนวณใหม่จากข้อมูลใน RAM ผิดแม้ 1 bit ค่าก็ไม่ตรง จึง return `"wrong sum"` และไม่ jump

- 12.4 [boot.h:23](programs/boot.h#L23)

  ```
  "dsb sy\n ic iallu\n"
  "dsb sy\n isb\n"
  "br %0" :: "r"(KERNEL));
  ```

  `dsb sy` รอให้การเขียน RAM เสร็จ `ic iallu` ล้าง instruction cache CPU จึงไม่รันคำสั่งเก่าของ address เดิม แล้ว `br` ไปที่ 0x80000

**To do**

- [ ] เปลี่ยน kernel โดย copy ไฟล์ใหม่ลง SD card

### บทที่ 13 Boot menu

**Overview**

เก็บ kernel ไว้มากกว่า 1 ตัว และกลับไปใช้ตัวเดิมเมื่อตัวใหม่ค้าง

- [ ] 13.1 Menu: เลือก kernel ด้วย keyboard
- [ ] 13.2 Kernel A กับ B: ตัวที่ใช้อยู่ กับตัวที่ทดลอง
- [ ] 13.3 Watchdog: reset เมื่อ kernel ค้าง

**Technical**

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

**Code**

- 13.1 [13-menu.c:12](programs/13-menu.c#L12)

  ```
  for (u32 begin = micros(); micros() - begin < 3000000; )
      if (!(REG(UART + 0x18) & 1 << 4))
          return REG(UART) | 32;
  return usual;
  ```

  ตรวจ UART ซ้ำจนครบ `3000000` microsecond มีตัวอักษรเข้ามาก็ return ทันที `| 32` เปลี่ยน B เป็น b ไม่มีใครกดก็ใช้ `usual`

- 13.2 [13-menu.c:18](programs/13-menu.c#L18)

  ```
  if (note[0] == 'T') {
      say("b did not come up, "); remember(0); }
  char c = menu(note[0] == 'W' ? 'b' : 'a');
  …
  if (note[0] != 'W') remember('T');
  ```

  `note` คือ 1 block บน card ก่อนรัน B เขียน `'T'` คือกำลังทดลอง เปิดครั้งถัดไปยังเป็น T แปลว่า B ค้าง จึงใช้ A ส่วน B ที่ทำงานได้เขียน `'W'` แล้วเป็นตัวหลัก

- 13.3 [boot.h:29](programs/boot.h#L29)

  ```
  REG(PM + 0x24) = 0x5A000000 | seconds << 16;
  REG(PM + 0x1C) = 0x5A000000 | 0x20;
  ```

  `PM + 0x24` คือ WDOG นับถอยหลัง 65536 ครั้งต่อวินาที ถึง 0 แล้ว chip reset เอง chip รับค่าเมื่อมี `0x5A000000` เท่านั้น ในเครื่องจำลองตั้ง 5 วินาที: B ค้าง แล้ว reset ที่ 5.0 วินาที

**To do**

- [ ] ใส่ kernel ที่ค้าง แล้วบอร์ดกลับมาใช้ kernel เดิมเอง

## Loop 4 Kernel ขั้นลึก

ท้าย loop ได้ OS v4: หลายโปรแกรมทำงานพร้อมกัน

```
        ลำดับ                  Overview
                                Technical

         OS v3
          │
          ▼
 ┌────► timer IRQ
 │        │
 │        ▼
 │ 14   Interrupt             ทำงานอื่นได้ระหว่างรอ keyboard
 │        │                     EL1, vector table, timer
 │        ▼
 │ 15   Scheduler             หลาย task สลับกันทำงาน
 │        │                     context switch, round-robin
 │        ▼
 │ 16   Memory management     แปลง address ผ่าน page table
 │        │                     page table, MMU, cache
 │        ▼
 │ 17   System call           โปรแกรมขอให้ kernel ทำงานแทน
 │        │                     EL0, SVC
 └────────┘
```

### บทที่ 14 Interrupt

**Overview**

Interrupt ให้ hardware แจ้ง CPU เอง kernel จึงไม่ต้อง polling

- [ ] 14.1 Exception level: เปลี่ยนจาก EL2 เป็น EL1
- [ ] 14.2 Vector table: VBAR_EL1 และการเก็บ register
- [ ] 14.3 Timer IRQ: generic timer และ interrupt controller
- [ ] 14.4 UART IRQ: รับ keyboard โดยไม่ polling

**Technical**

```
             EL2                  14.1 Exception level
              │                       ตั้ง HCR_EL2, SPSR_EL2, ELR_EL2
              │ eret
              ▼
             EL1
              │
              ▼
      VBAR_EL1 = table            14.2 Vector table
              │                       16 ช่อง ช่องละ 128 byte
              │                       IRQ ใน EL1 เข้าที่ +0x280
  ┌──────────►│
  │           ▼
  │      kernel loop
  │           │
  │     ┌─────┴─────┐
  │     ▼           ▼
  │   timer       UART            14.3 Timer IRQ
  │     │           │                 ตั้งเวลาด้วย CNTP_TVAL_EL0
  │     │           │             14.4 UART IRQ
  │     │           │                 มีตัวอักษรใน RX FIFO
  │     └─────┬─────┘
  │           ▼
  │     save registers                kernel loop หยุดชั่วคราว
  │           │
  │           ▼
  │        handler                    tick + 1 หรือส่งตัวอักษรกลับ
  │           │
  │           ▼
  │     restore, eret                 กลับไปทำต่อที่จุดเดิม
  └───────────┘
```

**Code**

- 14.1 [pi.h:30](programs/pi.h#L30)

  ```
  "msr hcr_el2, %0\n"
  …
  "msr spsr_el2, %2\n"
  "mov x9, sp\n msr sp_el1, x9\n"
  "adr x9, 1f\n msr elr_el2, x9\n"
  "eret\n1:"
  ```

  `spsr_el2` คือสถานะหลัง eret: EL1 และยังไม่รับ interrupt `elr_el2` คือ address ที่จะไปต่อ `eret` ใช้สองค่านี้ บรรทัดถัดไปจึงทำงานที่ EL1

- 14.2 [vectors.inc:51](programs/vectors.inc#L51)

  ```
  vectors:
      …
      place on_irq
  …
  on_irq:
      save
      mov  x0, sp
      bl   irq
      mov  sp, x0
      load
      eret
  ```

  IRQ จาก EL1 เข้าช่องที่ +0x280 คือ `place on_irq` จากนั้น `save` เก็บ x0-x30, ELR, SPSR ลง stack แล้วเรียก function `irq` ภาษา C `load` คืนค่าทั้งหมด และ `eret` กลับไปที่เดิม

- 14.3 [irq.h:6](programs/irq.h#L6)

  ```
  __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(f));
  __asm__ volatile("msr cntp_tval_el0, %0"
      :: "r"(f / per_second));
  …
  REG(0x40000040) = 1 << 1;
  ```

  `cntfrq_el0` คือความถี่ของ timer `f / per_second` คือจำนวนที่ต้องนับ เขียนลง `cntp_tval_el0` แล้วนับถึง 0 จึงเกิด IRQ register `0x40000040` ส่ง IRQ นี้ไปที่ core 0

- 14.4 [14-interrupt.c:7](programs/14-interrupt.c#L7)

  ```
  u32 who = REG(0x40000060);
  if (who & 1 << 1) { timer_again(10); ticks++; }
  if (who & 1 << 8)
      while (!(REG(UART + 0x18) & 1 << 4))
          put(REG(UART));
  ```

  `0x40000060` บอกแหล่งของ interrupt: `1 << 1` คือ timer `1 << 8` คืออุปกรณ์ กรณี UART อ่านจน FIFO ว่าง ระหว่างที่ไม่มีตัวอักษร kernel ทำงานอื่นได้

**To do**

- [ ] แสดงเวลาบนจอระหว่างที่ยังพิมพ์ได้

### บทที่ 15 Scheduler

**Overview**

Scheduler แบ่งเวลา CPU ให้หลาย task

- [ ] 15.1 Task: stack และ register
- [ ] 15.2 Context switch: เก็บและคืน register
- [ ] 15.3 Preemption: round-robin จาก timer IRQ

**Technical**

```
     task A         task B
     running         ready        15.1 Task
        │                             แต่ละ task มี stack
        │                             และ register ของตัวเอง
        ▼
    timer IRQ                     15.3 Preemption
        │                             ครบเวลาแล้วหยุด task ที่ทำงานอยู่
        ▼
     save A                       15.2 Context switch
        │                             เก็บ register ลง stack ของ A
        └──────────────┐
                       ▼
                    load B            คืน register จาก stack ของ B
                       │
                       ▼
                    running
                       │
                       ▼
                   timer IRQ
                       │
                       ▼
                    save B
        ┌──────────────┘
        ▼
     load A
        │
        ▼
     running                          round-robin: A, B, A, B
```

**Code**

- 15.1 [15-scheduler.c:4](programs/15-scheduler.c#L4)

  ```
  struct task { u64 *sp; u64 stack[512] BUFFER; };
  …
  u64 *sp = t->stack + 512 - 34;
  sp[31] = (u64)first;
  sp[32] = 0x345;
  t->sp = sp;
  ```

  แต่ละ task มี `stack` ของตัวเอง ตอนสร้างวางค่า 34 ช่องไว้บน stack เหมือน task เคยถูกหยุดมาแล้ว: `sp[31]` คือ address ที่จะเริ่ม `sp[32]` คือสถานะ: EL1 และรับ interrupt

- 15.3 [15-scheduler.c:13](programs/15-scheduler.c#L13)

  ```
  u64 *irq(u64 *sp) {
      timer_again(100);
      tasks[now].sp = sp;
      now = (now + 1) % 2;
      return tasks[now].sp;
  }
  ```

  timer เรียก function นี้ 100 ครั้งต่อวินาที `tasks[now].sp = sp` เก็บ stack ของ task ที่ถูกหยุด `(now + 1) % 2` เลือก task ถัดไปวนเป็นรอบ task ไม่ต้องเรียก yield

- 15.2 [vectors.inc:65](programs/vectors.inc#L65)

  ```
  on_irq:
      save
      mov  x0, sp
      bl   irq
      mov  sp, x0
      load
      eret
  ```

  `save` เก็บ register ลง stack ของ A `irq` ตอบ address ของ stack ของ B `mov sp, x0` เปลี่ยน stack จากนั้น `load` จึงคืน register ของ B และ `eret` ทำต่อที่ B หยุดไว้

**To do**

- [ ] รัน 2 task ที่ไม่มี yield ให้สลับกันเอง

### บทที่ 16 Memory management

**Overview**

Page table กำหนดว่า virtual address ไปที่ physical address ใด และใครใช้ได้

- [ ] 16.1 Page allocator: จัดสรร page ขนาด 4 KB
- [ ] 16.2 Page table: แปลง virtual address เป็น physical address
- [ ] 16.3 MMU: memory attribute ของ RAM และ device, เปิด cache

**Technical**

```
     ┌─────────────────┐
     │ page 4 KB  used │          16.1 Page allocator
     │ page 4 KB  free │              alloc: หา page ที่ free
     │ page 4 KB  free │              free: คืน page
     └────────┬────────┘
              ▼
        VA 0x403010               16.2 Page table
              │                       แบ่งเป็น 3 index กับ offset
              ▼
           L1 [0]                     bit 38-30
              │
              ▼
           L2 [2]                     bit 29-21
              │
              ▼
           L3 [3]                     bit 20-12
              │
              ▼
        PA 0x801010                   page 0x801000 + offset 0x010
              │
              ▼
             MMU                  16.3 MMU
              │                       แปลง address ทุกครั้งที่อ่านเขียน
        ┌─────┴─────┐
        ▼           ▼
       RAM        device              RAM: ใช้ cache
                                      device: ไม่ใช้ cache
```

**Code**

- 16.1 [mmu.h:34](programs/mmu.h#L34)

  ```
  for (u32 i = 0; i < PAGES; i++) {
      if (used[i]) continue;
      used[i] = 1;
      u64 page = POOL + i * 4096;
  …
  static void page_free(u64 page) {
      used[(page - POOL) / 4096] = 0; }
  ```

  `used` มี 1 ช่องต่อ 1 page หา page แรกที่ว่าง จองไว้ แล้วคำนวณ address จาก `POOL + i * 4096` การคืน page คือเขียน 0 ลงช่องเดิม

- 16.2 [mmu.h:46](programs/mmu.h#L46)

  ```
  u64 *entry = &l2[va >> 21 & 511];
  …
  u64 *l3 = (u64 *)(*entry & ~4095UL);
  l3[va >> 12 & 511] = pa | USED | PAGE | RAM;
  ```

  แต่ละชั้นใช้ 9 bit ของ virtual address เป็น index: `va >> 21 & 511` คือช่องใน L2 `va >> 12 & 511` คือช่องใน L3 ซึ่งเก็บ physical address ในเครื่องจำลอง: เขียนที่ 0x403010 แล้วอ่านได้ที่ 0x801010

- 16.3 [mmu.h:10](programs/mmu.h#L10)

  ```
  l2[i] = i << 21 | USED | VALID | (i < 504 ? RAM : DEVICE);
  …
  "orr x9, x9, #1\n"
  "orr x9, x9, #4\n"
  ```

  block ก่อน 504 (0x3F000000) เป็น `RAM` ใช้ cache ได้ ตั้งแต่นั้นเป็น `DEVICE` ห้ามใช้ cache เพราะค่าเปลี่ยนเอง แล้วเปิด MMU ด้วย bit 0 (`#1`) และ data cache ด้วย bit 2 (`#4`) ของ SCTLR_EL1

**To do**

- [ ] เปิด MMU แล้ว UART และจอยังทำงาน
- [ ] เขียนลง page ที่ไม่ได้ map แล้วได้ data abort

### บทที่ 17 System call

**Overview**

User program ทำงานที่ EL0 และขอให้ kernel ทำงานแทนผ่าน system call

- [ ] 17.1 User mode: EL0 กับ EL1
- [ ] 17.2 SVC: หมายเลข system call และ argument
- [ ] 17.3 Isolation: user program เข้าถึง memory ของ kernel ไม่ได้

**Technical**

```
     ┌─────────────────┐
     │ user program    │          17.1 User mode
     │ EL0             │              สั่ง hardware โดยตรงไม่ได้
     └──┬───────────┬──┘
        │           │
        ▼           ▼
      svc #0    ldr 0x80000       17.2 SVC
        │           │                 x8 = หมายเลข, x0 = argument
        ▼           ▼
      kernel    data abort        17.3 Isolation
       EL1          │                 memory ของ kernel เปิดเฉพาะ EL1
        │           ▼
        │ eret   stop                 kernel รายงานแล้วหยุด
        ▼
     x0 = 0                           กลับไป EL0 ทำคำสั่งถัดไป
```

**Code**

- 17.1 [17-syscall.c:35](programs/17-syscall.c#L35)

  ```
  "msr sp_el0, %0\n"
  "msr elr_el1, %1\n"
  "msr spsr_el1, %2\n"
  "eret" :: "r"(0x400000UL), "r"(0x200000UL), "r"(0x3C0UL));
  ```

  `0x3C0UL` ใน SPSR คือ EL0 `eret` จึงลงไป EL0 เริ่มที่ `0x200000UL` ด้วย stack ของตัวเอง ที่ EL0 เขียน system register และ address ของอุปกรณ์ไม่ได้

- 17.2 [17-syscall.c:8](programs/17-syscall.c#L8)

  ```
  " mov x8, #1\n"
  " svc #0\n"
  …
  if (why >> 26 == 0x15 && x[8] == 1) {
      say((char *)x[0]);
      x[0] = 0;
      return;
  }
  ```

  `svc #0` ทำให้ CPU เข้า vector table ที่ EL1 `0x15` ใน ESR คือมาจาก svc kernel อ่านหมายเลขจาก `x[8]` และ argument จาก `x[0]` ที่ save ไว้ แล้วเขียนผลลัพธ์กลับลง `x[0]`

- 17.3 [17-syscall.c:10](programs/17-syscall.c#L10)

  ```
  " mov x1, #0x80000\n"
  " ldr w2, [x1]\n"
  …
  l2[1] |= USER;
  ```

  `USER` เปิดให้ EL0 เฉพาะ 0x200000 ถึง 0x3FFFFF คำสั่ง `ldr w2, [x1]` อ่าน kernel ที่ `#0x80000` จึงเกิด data abort (class 24) โปรแกรมทดลองนี้ print แล้วหยุด

**To do**

- [ ] รัน user program ที่พิมพ์ข้อความผ่าน system call

## Loop 5 Bus และอุปกรณ์

ท้าย loop ได้ OS v5: ต่อ USB keyboard กับบอร์ดโดยตรง และโหลด kernel ผ่าน LAN

```
        ลำดับ                  Overview
                                Technical

         OS v4
          │
          ▼
   18   I2C, SPI              อ่าน sensor
          │                     clock, address, chip select
          ▼
   19   USB                   ต่อ keyboard กับบอร์ดโดยตรง
          │                     DWC2, enumeration, HID report
          ▼
 ┌────► reset
 │        │
 │        ▼
 │ 20   Network               โหลด kernel ใหม่ผ่าน LAN
 │        │                     USB LAN, DHCP, HTTP
 │        ▼
 │      OS v5
 └────────┘
```

### บทที่ 18 I2C, SPI

**Overview**

สอง bus ที่ sensor และจอขนาดเล็กใช้ ศึกษาถึงระดับสัญญาณ

- [ ] 18.1 I2C: start, address 7 bit, ACK, stop
- [ ] 18.2 SPI: clock, mode, chip select
- [ ] 18.3 Driver: อ่าน sensor 1 ตัว

**Technical**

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

**Code**

- 18.1 [18-i2c.c:5](programs/18-i2c.c#L5)

  ```
  static void start(u32 bytes, u32 read) {
      REG(STATUS) = 0x302;
      REG(LENGTH) = bytes;
      REG(CONTROL) = 0x8080 | read;
  }
  …
  REG(ADDRESS) = 0x48;
  ```

  `0x8080` เปิด controller และสั่ง START จากนั้น controller ส่ง address `0x48` กับทิศทาง `read` รอ ACK และส่ง STOP เอง ไม่มีอุปกรณ์ตอบ: bit error ใน STATUS เป็น 1

- 18.3 [18-i2c.c:14](programs/18-i2c.c#L14)

  ```
  start(1, 0); REG(FIFO) = 0; wait(2);
  start(2, 1);
  for (int i = 0; i < 2; i++) {
      wait(0x20); value = value << 8 | REG(FIFO); }
  ```

  `start(1, 0)` เขียน 1 byte เพื่อเลือก register 0 `start(2, 1)` อ่าน 2 byte byte แรกเป็นส่วนบน ในเครื่องจำลองได้ 0x1900 หารด้วย 256 คือ 25.0 C

- 18.2 [18-spi.c:5](programs/18-spi.c#L5)

  ```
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

**To do**

- [ ] แสดงค่าจาก sensor บนจอ

### บทที่ 19 USB

**Overview**

USB มีหลายชั้นที่สุดใน 5 bus ท้ายบทต่อ keyboard กับบอร์ดได้โดยตรง

- [ ] 19.1 Host controller: DWC2
- [ ] 19.2 Enumeration: descriptor, address, configuration
- [ ] 19.3 HID: report 8 byte ของ keyboard

**Technical**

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
  │           │                       ถามทุก 10 ms
  │           ▼
  │     report 8 byte                 byte 0 = Shift, Ctrl, Alt
  │           │                       byte 2-7 = key ที่กดอยู่
  │           ▼
  │      0x04 = 'a'                   แปลง key code เป็นตัวอักษร
  └───────────┘
```

**Code**

- 19.1 [19-usb.c:39](programs/19-usb.c#L39)

  ```
  REG(CONFIG) |= 1 << 29; rest(50000);
  REG(AHB) = 1 << 5;
  …
  while (!(REG(PORT) & 1)) {}
  rest(100000);
  REG(PORT) = 1 << 12 | 1 << 8; rest(50000);
  REG(PORT) = 1 << 12; rest(20000);
  ```

  `1 << 29` ให้ DWC2 เป็นฝั่ง host `1 << 5` ให้อ่านเขียน RAM เอง (DMA) รอ bit 0 ของ PORT คือมีอุปกรณ์เสียบ แล้วสั่ง port reset ด้วย `1 << 8` นาน 50 ms อุปกรณ์จะตอบที่ address 0

- 19.2 [19-usb.c:57](programs/19-usb.c#L57)

  ```
  control(0x80, 6, 0x100, d, 8);
  if (d[7] == 16 || d[7] == 32 || d[7] == 64) packet = d[7];
  control(0x00, 5, 1, 0, 0); address = 1; rest(10000);
  …
  control(0x80, 6, 0x200, d, all);
  …
  control(0x00, 9, d[5], 0, 0);
  ```

  ค่าที่สองคือ request: 6 คือ GET_DESCRIPTOR `0x100` ถามอุปกรณ์ `0x200` ถาม configuration, 5 คือ SET_ADDRESS, 9 คือ SET_CONFIGURATION หลังจากนี้อุปกรณ์จึงเริ่มทำงาน

- 19.3 [19-usb.c:75](programs/19-usb.c#L75)

  ```
  if (!transfer(1, 1, pid, now, 8)) continue;
  pid = DATA0 + DATA1 - pid;
  for (int i = 2; i < 8; i++) {
      int held = 0;
      for (int k = 2; k < 8; k++) held |= now[i] == before[k];
      if (now[i] && !held && letter(now[i])) put(letter(now[i]));
  ```

  ถามทุก 10 ms: ไม่มีอะไรเปลี่ยน อุปกรณ์ตอบ NAK จึง `continue` มี report ใหม่ เทียบ byte 2-7 กับครั้งก่อน `!held` คือ key ที่เพิ่งกด แล้ว `letter` แปลง key code เป็นตัวอักษร

**To do**

- [ ] ต่อ USB keyboard กับบอร์ดแล้วพิมพ์ได้โดยไม่ใช้คอมพิวเตอร์

### บทที่ 20 Network

**Overview**

ให้บอร์ดขอ kernel จากคอมพิวเตอร์ผ่านสาย LAN ด้วย HTTP โดยไม่ถอด SD card  
ทำงานในเครื่องจำลองกับ adapter ชนิด CDC-ECM ยังไม่ได้ลองบนบอร์ดจริง

- [ ] 20.1 USB LAN adapter: CDC-ECM, bulk transfer
- [ ] 20.2 Protocol: ARP, IPv4, DHCP, TCP, HTTP
- [ ] 20.3 Network boot: ตรวจความยาวและ CRC-32, jump

**Technical**

```
           20-network                 ย้ายตัวเองไป 0x1000000
              │
              ▼
       USB LAN adapter            20.1 USB LAN adapter
              │                       CDC-ECM, bulk IN และ OUT
              ▼
            DHCP                  20.2 Protocol
              │                       ได้ IP, router, boot file
              ▼
             ARP                      IP นี้คือ MAC อะไร
              │
              ▼
             TCP                      นับทุก byte, ของหายส่งใหม่
              │
              ▼
       GET /kernel.img                HTTP
              │
              ▼
       length, CRC-32             20.3 Network boot
              │
        ┌─────┴─────┐
        ▼           ▼
      same        wrong
        │           │
        ▼           ▼
     0x80000      stop                ไม่เริ่มอะไรเลย
```

**Code**

- 20.1 [net-usb.h:112](programs/net-usb.h#L112)

  ```
  if (p[5] == 2 && p[6] == 6) ecm = 1;
  …
  if (p[2] & 0x80) in = p[2] & 15; else out = p[2] & 15;
  ```

  class 2 subclass 6 คือ ECM `p[2] & 0x80` คือ bit ที่บอกทิศของ endpoint ได้ bulk endpoint หนึ่งคู่: `in` รับ frame `out` ส่ง frame

- 20.2 [net-tcp.h:48](programs/net-tcp.h#L48)

  ```
  u32 n = p.n - header, skip = wanted - number;
  if (skip > n) {
  ```

  `number` คือเลขของ byte แรกใน segment `skip` คือส่วนที่เรามีแล้ว ถ้ามากกว่า `n` แปลว่าไม่ใช่อันถัดไป: มีของหายอยู่ข้างหน้า หรือเป็นของเก่า

- 20.3 [20-network.c:142](programs/20-network.c#L142)

  ```
  u32 sum = crc32(body, size);
  if (sum != four(body + size)) return "wrong sum";
  …
  copy((u8 *)KERNEL, body, size);
  ```

  4 byte ท้ายไฟล์คือ CRC-32 ของส่วนที่เหลือ เหมือนบทที่ 13 ตรงแล้วเท่านั้นจึง `copy` ไป 0x80000 แล้วจึง jump

**To do**

- [ ] เปลี่ยน kernel ผ่าน LAN โดยไม่ถอด SD card
