# บทที่ 15 Scheduler

Loop 4 Kernel ขั้นลึก · [← 14 Interrupt](14-interrupt.md) · [สารบัญ](README.md) · [16 Memory management →](16-memory-management.md)

[![บทที่ 15 Scheduler ทั้งบทในภาพเดียว](pictures/15-scheduler-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/15-scheduler.png)

<sub>กดที่ภาพเพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>

[![บทที่ 15 Scheduler: Overview และผัง](pictures/15-scheduler-1-overview.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/15-scheduler.png)

[![บทที่ 15 Scheduler: โค้ดจริงของแต่ละหัวข้อ](pictures/15-scheduler-2-code.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/15-scheduler.png)

## Overview

Scheduler แบ่งเวลา CPU ให้หลาย task

- **15.1 Task**: stack, register และ state
- **15.2 Context switch**: เก็บและคืน register
- **15.3 Preemption**: round-robin จาก timer IRQ

## Technical

```
     task A         task B
     running         ready        15.1 Task
        │                             แต่ละ task มี stack, register
        │                             และ state ของตัวเอง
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

## Code

### 15.1 Task

[programs/15-scheduler.c:4](../programs/15-scheduler.c#L4)

```c
struct task { u64 *sp; u64 stack[512] BUFFER; };
…
u64 *sp = t->stack + 512 - 34;
sp[31] = (u64)first;
sp[32] = 0x345;
t->sp = sp;
```

แต่ละ task มี `stack` ของตัวเอง ตอนสร้างวางค่า 34 ช่องไว้บน stack เหมือน task เคยถูกหยุดมาแล้ว: `sp[31]` คือ address ที่จะเริ่ม `sp[32]` คือสถานะ: EL1 และรับ interrupt

### 15.3 Preemption

[programs/15-scheduler.c:13](../programs/15-scheduler.c#L13)

```c
u64 *irq(u64 *sp) {
    timer_again(100);
    tasks[now].sp = sp;
    now = (now + 1) % 2;
    return tasks[now].sp;
}
```

timer เรียก function นี้ 100 ครั้งต่อวินาที `tasks[now].sp = sp` เก็บ stack ของ task ที่ถูกหยุด `(now + 1) % 2` เลือก task ถัดไปวนเป็นรอบ task ไม่ต้องเรียก yield

### 15.2 Context switch

[programs/vectors.inc:65](../programs/vectors.inc#L65)

```asm
on_irq:
    save
    mov  x0, sp
    bl   irq
    mov  sp, x0
    load
    eret
```

`save` เก็บ register ลง stack ของ A `irq` ตอบ address ของ stack ของ B `mov sp, x0` เปลี่ยน stack จากนั้น `load` จึงคืน register ของ B และ `eret` ทำต่อที่ B หยุดไว้

## รันดู

```
just prove 15          # build แล้วทดสอบในเครื่องจำลอง
just run 15         # เห็นผลใน Terminal หยุดด้วย Ctrl-A แล้ว X
```

## To do

- [ ] รัน 2 task ที่ไม่มี yield ให้สลับกันเอง

---

[← 14 Interrupt](14-interrupt.md) · [สารบัญ](README.md) · [16 Memory management →](16-memory-management.md)

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) แก้ที่นั่นครับ</sub>
