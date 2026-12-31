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

## บทเรียน

เปิดไฟล์เหล่านี้ใน `programs/` ไว้ข้าง ๆ: `02-gpio.S`

### เขียน memory แล้วไฟติด

อุปกรณ์ใน chip มี register ของตัวเอง และแต่ละ register มี address เหมือน RAM เขียนค่าลงไป อุปกรณ์ก็ทำงานตามค่านั้น GPIO เริ่มที่ 0x3F200000 เรียกว่า base address ส่วนตำแหน่งของแต่ละ register นับจาก base เรียกว่า offset

GPIO (general purpose input/output) คือขาสัญญาณของ chip ที่โปรแกรมสั่งให้เป็น 0 V หรือ 3.3 V หรืออ่านระดับได้ ขาหนึ่งเรียกว่า pin บทนี้สั่ง GPIO 29 ซึ่งต่อกับไฟ ACT LED บน Raspberry Pi 3 A+

### อ่านคำสั่งใน 02-gpio.S

`x0`, `w1` คือ register ในตัว CPU ส่วน GPFSEL2 เป็น register ของอุปกรณ์ สองอย่างนี้ชื่อเรียกเหมือนกันแต่อยู่คนละที่

| คำสั่ง | ทำอะไร |
|---|---|
| `ldr x0, =0x3F200000` | ใส่เลข 0x3F200000 ลง `x0` |
| `ldr w1, [x0, #0x08]` | อ่าน 32 bit ที่ address `x0 + 8` มาเก็บใน `w1` |
| `str w1, [x0, #0x08]` | เขียน `w1` กลับไปที่ address เดียวกัน |
| `bic w1, w1, #(7 << 27)` | ล้าง 3 bit ตั้งแต่ bit 27 ให้เป็น 0 |
| `orr w1, w1, #(1 << 27)` | ตั้ง bit 27 ให้เป็น 1 |
| `mov w2, #(1 << 29)` | ใส่เลขที่มีแค่ bit 29 เป็น 1 ลง `w2` |
| `tbz w3, #29, high` | ถ้า bit 29 ของ `w3` เป็น 0 กระโดดไป `high` |
| `bl delay` และ `ret` | เรียก `delay` และกลับมาที่คำสั่งถัดไป |
| `b again` | กระโดดไป `again` |

### หา 3 bit ที่ถูกต้อง

pin หนึ่งทำได้หลายหน้าที่ จึงต้องบอกก่อนว่าเป็น output แต่ละ pin ใช้ 3 bit register หนึ่งมี 32 bit จึงเก็บได้ 10 pin

- 29 หาร 10 ได้ 2 จึงอยู่ใน GPFSEL2 (offset 0x08)
- เหลือเศษ 9 และ 9 x 3 = 27 จึงเป็น bit 27 ถึง 29
- 001 คือ output

ใน register เดียวกันมี pin 20 ถึง 28 อยู่ด้วย เราจึงไม่เขียนทับทั้งหมด แต่อ่านค่าเดิม (`ldr`) ล้างเฉพาะ 3 bit ของเรา (`bic`) ใส่ค่าใหม่ (`orr`) แล้วเขียนกลับ (`str`) วิธีนี้เรียกว่า read-modify-write และบทต่อ ๆ ไปใช้อีกหลายครั้ง

### Set กับ clear แยกกัน

การเปิดและปิดใช้คนละ register เขียน 1 ที่ bit 29 ของ GPSET0 ให้ pin เป็น 3.3 V เขียน 1 ที่ bit เดียวกันของ GPCLR0 ให้เป็น 0 V bit ที่เป็น 0 ไม่มีผลอะไร จึงสั่ง pin เดียวได้โดยไม่ต้องอ่านค่าเดิมก่อน

### ถาม pin ว่าเป็นอย่างไรจริง ๆ

GPLEV0 อ่านระดับที่ pin โปรแกรมของเราวนอ่านจนกว่า bit 29 จะเป็น 1 แล้วจึงไปต่อ การวนถามซ้ำแบบนี้เรียกว่า polling

### รอโดยไม่มีนาฬิกา

`delay` ลบเลขจาก 0x4000000 ลงไปถึง 0

```asm
delay:
    mov  x3, #0x4000000
1:  subs x3, x3, #1
    b.ne 1b
    ret
```

`subs` ลบแล้วจำไว้ว่าผลเป็น 0 หรือไม่ `b.ne 1b` กระโดดกลับไปที่ label `1` ถ้าผลยังไม่เป็น 0 การวนนี้ใช้เวลาเท่าไรขึ้นกับความเร็วของ CPU จึงไม่แม่นยำ บทที่ 8 เริ่มใช้ system timer ที่นับเวลาจริง และบทที่ 14 ให้ timer แจ้ง CPU เอง

### ลองแก้ดู

ใน `programs/02-gpio.S` ให้คำสั่งที่เปิดไฟเขียนลง GPCLR0 แทน GPSET0

```diff
-    str  w2, [x0, #0x1C]            // GPSET0: 3.3 V
+    str  w2, [x0, #0x28]
```

`just prove 2` บอกว่า `GPLEV0 bit 29 was [0]` ในเครื่องจำลอง pin ไม่เคยเป็น 1 โปรแกรมจึงวนอยู่ที่ `high` ตลอดไป นี่คือข้อเสียของ polling ที่ไม่มีเวลาสิ้นสุด: ถ้าสิ่งที่รอไม่เกิดขึ้น ทั้งเครื่องหยุดไปด้วย

### เครื่องจำลองไม่เหมือนบอร์ดทุกอย่าง

เราลองลบบรรทัดที่ตั้ง pin เป็น output แล้วรันใน QEMU ปรากฏว่า GPLEV0 ยังเปลี่ยนเป็น 1 และ 0 เหมือนเดิม QEMU ไม่ได้ดูหน้าที่ของ pin ก่อน ตามเอกสารของ chip บนบอร์ดจริง pin ที่เป็น input จะไม่ขับไฟ (ยังไม่ได้ลองบนบอร์ด) ผ่านใน QEMU จึงยังไม่ได้แปลว่าไฟจะติดบนบอร์ด

### คำถาม

<details><summary>GPIO 14 อยู่ใน register ไหน bit ไหน?</summary>

14 หาร 10 ได้ 1 เศษ 4 จึงอยู่ใน GPFSEL1 bit 12 ถึง 14 (4 x 3 = 12) บทที่ 3 ใช้ pin นี้

</details>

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

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) และ [course/lessons](https://github.com/nat-build-with-oracle/egg-os/tree/main/course/lessons) แก้ที่นั่นครับ</sub>
