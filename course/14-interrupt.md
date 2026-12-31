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
  │        handler                    tick + 1 หรือเก็บตัวอักษร
  │           │
  │           ▼
  │     restore, eret                 กลับไปทำต่อที่จุดเดิม
  └───────────┘
```

## Code

### 14.1 Exception level

[programs/pi.h:27](../programs/pi.h#L27)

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

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) แก้ที่นั่นครับ</sub>
