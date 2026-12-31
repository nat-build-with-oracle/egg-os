# บทที่ 2 GPIO register

Loop 1 Make it work · [← 1 Kernel](01-kernel.md) · [สารบัญ](README.md) · [3 Bus →](03-bus.md)

[![บทที่ 2 GPIO register ทั้งบทในภาพเดียว](pictures/02-gpio-register-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/02-gpio-register.png)

<sub>กดที่ภาพเพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>

[![บทที่ 2 GPIO register: Overview และผัง](pictures/02-gpio-register-1-overview.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/02-gpio-register.png)

[![บทที่ 2 GPIO register: โค้ดจริงของแต่ละหัวข้อ](pictures/02-gpio-register-2-code.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/02-gpio-register.png)

## Overview

Register ของอุปกรณ์อยู่ที่ address คงที่ เขียนแต่ละ bit เพื่อสั่ง hardware  
บทนี้สั่ง GPIO 29 ซึ่งต่อกับไฟ ACT LED บนบอร์ด

- **2.1 Register**: ขนาด 32 bit, base address และ offset
- **2.2 Function select**: GPFSEL, 3 bit ต่อ 1 pin
- **2.3 Set และ clear**: GPSET, GPCLR, 1 bit ต่อ 1 pin
- **2.4 Level**: GPLEV อ่านระดับจริงของ pin

## Technical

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

## Code

### 2.1 Register

[programs/02-gpio.S:5](../programs/02-gpio.S#L5)

```asm
ldr  x0, =0x3F200000
ldr  w1, [x0, #0x08]
```

`x0` เก็บ base address ของ GPIO `#0x08` คือ offset ของ GPFSEL2 `w1` คือครึ่งล่าง 32 bit ของ x1 จึงอ่านได้พอดี 1 register ของอุปกรณ์

### 2.2 Function select

[programs/02-gpio.S:7](../programs/02-gpio.S#L7)

```asm
bic  w1, w1, #(7 << 27)
orr  w1, w1, #(1 << 27)
str  w1, [x0, #0x08]
```

pin 29 ใช้ bit 27 ถึง 29: `bic` ล้างทั้ง 3 bit แล้ว `orr` ใส่ 001 คือ output เราแก้จากค่าที่อ่านมา pin อื่นใน register เดียวกันจึงไม่เปลี่ยน

### 2.3 Set และ clear

[programs/02-gpio.S:10](../programs/02-gpio.S#L10)

```asm
mov  w2, #(1 << 29)
…
str  w2, [x0, #0x1C]
…
str  w2, [x0, #0x28]
```

เขียน 1 ที่ bit 29 ของ GPSET0 (`#0x1C`) pin เป็น 3.3 V เขียนที่ GPCLR0 (`#0x28`) pin เป็น 0 V bit ที่เป็น 0 ไม่มีผล จึงไม่ต้องอ่านค่าเดิมก่อน

### 2.4 Level

[programs/02-gpio.S:13](../programs/02-gpio.S#L13)

```asm
high:
    ldr  w3, [x0, #0x34]
    tbz  w3, #29, high
```

`tbz` ตรวจ bit 29 ของ GPLEV0 (`#0x34`) ถ้ายังเป็น 0 กลับไปอ่านใหม่ โปรแกรมไปต่อเมื่อระดับที่ pin เป็น 1 จริง

## รันดู

```
just prove 2          # build แล้วทดสอบในเครื่องจำลอง
just run 2          # เห็นผลใน Terminal หยุดด้วย Ctrl-A แล้ว X
```

## To do

- [ ] อ่าน GPLEV0 บน QEMU แล้วเห็น bit 29 เปลี่ยนเป็น 1 และ 0
- [ ] ทำให้ ACT LED กะพริบบนบอร์ดจริง

---

[← 1 Kernel](01-kernel.md) · [สารบัญ](README.md) · [3 Bus →](03-bus.md)

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) แก้ที่นั่นครับ</sub>
