# บทที่ 14 Interrupt

Loop 4 Kernel ขั้นลึก · [← 13 Boot menu](13-boot-menu.md) · [สารบัญ](README.md) · [15 Scheduler →](15-scheduler.md)

[![บทที่ 14 Interrupt ทั้งบทในภาพเดียว](pictures/14-interrupt-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/14-interrupt.png)

<sub>กดที่ภาพเพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>

[![บทที่ 14 Interrupt: Overview และผัง](pictures/14-interrupt-1-overview.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/14-interrupt.png)

[![บทที่ 14 Interrupt: โค้ดจริงของแต่ละหัวข้อ](pictures/14-interrupt-2-code.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/14-interrupt.png)

## Overview

Interrupt ให้ hardware แจ้ง CPU เอง kernel จึงไม่ต้อง polling

- **14.1 Exception level**: เปลี่ยนจาก EL2 เป็น EL1
- **14.2 Vector table**: VBAR_EL1 และการเก็บ register
- **14.3 Timer IRQ**: generic timer และ interrupt controller
- **14.4 UART IRQ**: รับ keyboard โดยไม่ polling

## Technical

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

## บทเรียน

ไฟล์ที่ควรเปิดข้างบทนี้ อยู่ใน `programs/` คือ `14-interrupt.c`, `irq.h`, `vectors.inc`, `pi.h`

### เลิกถามซ้ำ

ตั้งแต่บทที่ 2 เรารอด้วยการวนถาม ระหว่างนั้นทำอย่างอื่นไม่ได้ interrupt กลับทิศทาง: อุปกรณ์แจ้ง CPU เอง CPU หยุดงานที่ทำอยู่ จัดการ แล้วกลับไปทำต่อที่เดิม สัญญาณ interrupt ที่อุปกรณ์ส่งถึง CPU เรียกว่า IRQ

### ลงจาก EL2 ไป EL1

kernel ปกติอยู่ที่ EL1 เราเริ่มที่ EL2 จึงต้องลงมา ไม่มีคำสั่งสำหรับลงระดับโดยตรง ใช้ `eret` ซึ่งแปลว่ากลับจาก exception (เหตุที่ทำให้ CPU หยุดงานแล้วกระโดดไปหา kernel interrupt เป็นชนิดหนึ่ง) เราเขียนปลายทางลง `elr_el2` และระดับที่ต้องการลง `spsr_el2` แล้วสั่ง `eret` CPU ทำตามเหมือนเคยมาจากที่นั่นจริง ๆ บทที่ 17 ใช้วิธีเดียวกันเพื่อลงไป EL0

ค่าใน `to_el1` (ดู `pi.h`)

- `hcr_el2` bit 31 (RW) = 1 ให้ EL1 เป็น AArch64
- `spsr_el2` = 0x3C5: 4 bit ล่างเป็น 5 คือ EL1 ที่ใช้ `sp_el1` ส่วน bit 6 ถึง 9 (F, I, A, D) เป็น 1 คือปิดไว้ก่อน ที่สำคัญในบทนี้คือ bit 7 (I) ซึ่งปิด IRQ

### Vector table

เมื่อเกิด interrupt CPU กระโดดไปที่ตารางซึ่ง `VBAR_EL1` ชี้อยู่ ตารางมี 16 ช่อง ช่องละ 128 byte และต้องเริ่มที่ address ที่หารด้วย 2048 ลงตัว ช่อง +0x280 คือ IRQ ที่เกิดขณะอยู่ EL1

งานที่ถูกขัดไม่รู้ตัวว่าถูกขัด register ทุกตัวจึงต้องกลับมาเหมือนเดิม `save` เก็บ x0 ถึง x30 กับ ELR (address ที่จะกลับไป) และ SPSR (สถานะของ CPU ตอนถูกขัด) ลง stack รวม 33 ค่า คือ 264 byte แต่จอง 272 byte เพราะ `sp` ต้องหารด้วย 16 ลงตัว เรียก `irq` ในภาษา C แล้ว `load` คืนทั้งหมด และ `eret` กลับไป

### Timer

timer ของ core นับลงจากค่าที่เราตั้ง `cntfrq_el0` บอกว่าหนึ่งวินาทีนับกี่ครั้ง หารด้วย 10 จึงได้ interrupt 10 ครั้งต่อวินาที ใน `irq` ต้องตั้งค่าใหม่ทุกครั้ง ทั้งเพื่อขอครั้งถัดไป และเพื่อบอกว่าครั้งนี้จัดการแล้ว

### UART

IMSC เลือกเหตุที่ให้ UART แจ้ง เราเปิดสองอย่าง คือ RX FIFO มีตัวอักษรถึงระดับที่กำหนด (bit 4) และมีตัวอักษรค้างอยู่สักพักโดยไม่มีตัวใหม่ (bit 6) อย่างหลังทำให้พิมพ์ตัวเดียวก็ได้รับ `irq` อ่านจน FIFO ว่าง การอ่านทำให้สัญญาณหายไป register 0x40000060 บอกว่าใครเรียก: bit 1 คือ timer, bit 8 คืออุปกรณ์อื่น

จะได้ UART interrupt ต้องเปิดสามชั้น

1. ที่ UART: IMSC (`uart_irq_on`)
2. ที่ interrupt controller ของ chip: เขียน bit 25 ลง 0x3F00B214 (Enable IRQs 2 ครอบคลุมหมายเลข 32 ถึง 63 จึงเป็นหมายเลข 57 คือ UART)
3. ที่ CPU: `msr daifclr, #2` ใน `irq_on` เลิกปิด IRQ

ส่วน timer เปิดที่ 0x40000040 bit 1 และ `cntp_ctl_el0` (`timer_on`)

### volatile

`ticks` ถูกเปลี่ยนใน `irq` แต่อ่านใน `main` compiler มองไม่เห็นความเกี่ยวข้องนี้ ถ้าไม่ใส่ `volatile` มันอาจอ่านครั้งเดียวแล้วใช้ค่าเดิมตลอด `wfi` ให้ core หลับจนมี interrupt CPU จึงไม่ทำงานเปล่า

`just run 14` แล้วพิมพ์อะไรก็ได้ จุดขึ้นทุกวินาที และตัวอักษรขึ้นทันทีระหว่างจุด (ในเครื่องจำลอง)

โปรแกรมนี้ไม่เปิดจอ To do ที่ให้แสดงเวลาบนจอเป็นงานต่อยอด ใช้ `screen.h` จากบทที่ 5

### ลองแก้ดู

ใน `programs/14-interrupt.c` ไม่ตั้ง timer ใหม่

```diff
-    if (who & 1 << 1) { timer_again(10); ticks++; }
+    if (who & 1 << 1) { ticks++; }
```

`just run 14` พิมพ์ `EL1` แล้วเงียบ ไม่มีจุดเลย (ในเครื่องจำลอง) timer ยังแจ้งอยู่เพราะไม่มีใครตั้งใหม่ พอ `eret` ก็เกิด interrupt ซ้ำทันที `main` จึงไม่ได้รันต่อ ถ้าพิมพ์ ตัวอักษรยังขึ้นเพราะ `irq` ยังถูกเรียกอยู่ อาการนี้เรียกว่า interrupt storm

ลองเสร็จแล้วใส่ `timer_again(10);` กลับ

### คำถาม

<details><summary>ทำไม irq ควรทำงานให้สั้นที่สุด?</summary>

ระหว่างอยู่ใน `irq` CPU ปิด IRQ อื่นไว้ ถ้านานเกินไป ตัวอักษรอาจล้น FIFO และหายไป ในโปรแกรมนี้ `irq` จึงทำแค่นับ และส่งตัวอักษรที่เข้ามากลับออกไป ส่วนการพิมพ์จุดทำใน `main`

</details>

## Code

### 14.1 Exception level

[programs/pi.h:30](../programs/pi.h#L30)

```c
"msr hcr_el2, %0\n"
…
"msr spsr_el2, %2\n"
"mov x9, sp\n msr sp_el1, x9\n"
"adr x9, 1f\n msr elr_el2, x9\n"
"eret\n1:"
```

`spsr_el2` คือสถานะหลัง eret: EL1 และยังไม่รับ interrupt `elr_el2` คือ address ที่จะไปต่อ `eret` ใช้สองค่านี้ บรรทัดถัดไปจึงทำงานที่ EL1

### 14.2 Vector table

[programs/vectors.inc:51](../programs/vectors.inc#L51)

```asm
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

### 14.3 Timer IRQ

[programs/irq.h:6](../programs/irq.h#L6)

```c
__asm__ volatile("mrs %0, cntfrq_el0" : "=r"(f));
__asm__ volatile("msr cntp_tval_el0, %0"
    :: "r"(f / per_second));
…
REG(0x40000040) = 1 << 1;
```

`cntfrq_el0` คือความถี่ของ timer `f / per_second` คือจำนวนที่ต้องนับ เขียนลง `cntp_tval_el0` แล้วนับถึง 0 จึงเกิด IRQ register `0x40000040` ส่ง IRQ นี้ไปที่ core 0

### 14.4 UART IRQ

[programs/14-interrupt.c:7](../programs/14-interrupt.c#L7)

```c
u32 who = REG(0x40000060);
if (who & 1 << 1) { timer_again(10); ticks++; }
if (who & 1 << 8)
    while (!(REG(UART + 0x18) & 1 << 4))
        put(REG(UART));
```

`0x40000060` บอกแหล่งของ interrupt: `1 << 1` คือ timer `1 << 8` คืออุปกรณ์ กรณี UART อ่านจน FIFO ว่าง ระหว่างที่ไม่มีตัวอักษร kernel ทำงานอื่นได้

## รันดู

```
just prove 14          # build แล้วทดสอบในเครื่องจำลอง
just run 14         # เห็นผลใน Terminal หยุดด้วย Ctrl-A แล้ว X
```

## To do

- [ ] แสดงเวลาบนจอระหว่างที่ยังพิมพ์ได้

---

[← 13 Boot menu](13-boot-menu.md) · [สารบัญ](README.md) · [15 Scheduler →](15-scheduler.md)

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) และ [course/lessons](https://github.com/nat-build-with-oracle/egg-os/tree/main/course/lessons) แก้ที่นั่นครับ</sub>
