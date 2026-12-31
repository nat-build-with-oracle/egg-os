# บทที่ 15 Scheduler

Loop 4 Kernel ขั้นลึก · [← 14 Interrupt](14-interrupt.md) · [สารบัญ](README.md) · [16 Memory management →](16-memory-management.md)

[![บทที่ 15 Scheduler ทั้งบทในภาพเดียว](pictures/15-scheduler-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/15-scheduler.png)

<sub>กดที่ภาพเพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>

[![บทที่ 15 Scheduler: Overview และผัง](pictures/15-scheduler-1-overview.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/15-scheduler.png)

[![บทที่ 15 Scheduler: โค้ดจริงของแต่ละหัวข้อ](pictures/15-scheduler-2-code.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/15-scheduler.png)

## Overview

Scheduler แบ่งเวลา CPU ให้หลาย task

- **15.1 Task**: stack และ register
- **15.2 Context switch**: เก็บและคืน register
- **15.3 Preemption**: round-robin จาก timer IRQ

## Technical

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

## บทเรียน

ไฟล์ที่ควรเปิดข้างบทนี้ อยู่ใน `programs/` คือ `15-scheduler.c`, `irq.h`, `vectors.inc`

### หนึ่ง core หลายงาน

core หนึ่งรันได้ทีละงาน แต่ถ้าสลับงานเร็วพอ จะดูเหมือนทำพร้อมกัน ส่วนที่เลือกว่าตอนนี้ให้ใครรันคือ scheduler

### Task คืออะไร

งานที่หยุดไว้กลางคันแล้วทำต่อได้ ต้องจำแค่สองอย่าง คือค่าใน register และ stack ของมัน บทที่ 14 เก็บ register ลง stack อยู่แล้ว ดังนั้นถ้าแต่ละ task มี stack ของตัวเอง สิ่งที่ scheduler ต้องจำต่อ task เหลือค่าเดียว: `sp`

`struct task` ของเราจึงมีแค่ `sp` กับ `stack` ผังเขียน state ด้วย (เช่น รออยู่ หรือพร้อมรัน) แต่โปรแกรมนี้ยังไม่มี ทุก task พร้อมรันเสมอ

### Context switch

ดู `on_irq` ใน `vectors.inc`

```
save            เก็บ register ลง stack ของ task ที่ถูกหยุด
bl   irq        ส่ง sp ให้ ได้ sp กลับมา
mov  sp, x0     เปลี่ยน stack
load            คืน register จาก stack ใหม่
eret            ไปต่อในอีก task
```

บทที่ 14 คืน `sp` เดิม จึงกลับไปงานเดิม บทนี้คืน `sp` ของอีก task `load` กับ `eret` ไม่รู้เลยว่าเปลี่ยนคนแล้ว การสลับทั้งหมดอยู่ที่บรรทัดเดียว

### Task ใหม่ที่ยังไม่เคยรัน

task ใหม่ไม่เคยถูกหยุด จึงไม่มีอะไรบน stack `create` จัด stack ให้เหมือนเพิ่งถูกหยุดก่อนคำสั่งแรก: ช่อง 31 (ELR) เป็น address ของ function ช่อง 32 (SPSR คือสถานะของ CPU ที่จะใช้ตอนกลับ) เป็น 0x345 4 bit ล่างคือ 5 = EL1 ใช้ `sp_el1` bit 7 (ปิด IRQ) เป็น 0 จึงรับ interrupt ได้ ส่วน 0x3C5 ในบทที่ 14 มี bit 7 เป็น 1 พื้นที่คือ 34 ช่อง ช่องละ 8 byte เท่ากับ 272 byte พอดีกับ `load`

มีแค่ `b` ที่ต้อง `create` ส่วน `a` คือ `main` ที่รันอยู่แล้ว เป็น `tasks[0]` เพราะ `now` เริ่มที่ 0 register ของมันถูกเก็บตอนถูกหยุดครั้งแรก

ถ้า SPSR ปิด interrupt ไว้ task นั้นจะได้รันแล้วไม่มีวันถูกหยุดอีกเลย

### Preemption

`a` และ `b` วนไม่สิ้นสุดและไม่เคยยอมหยุดเอง timer หยุดให้ 100 ครั้งต่อวินาที แล้ว `irq` เลือก task ถัดไปวนไป เรียกว่า round-robin ข้อดีคืองานที่ค้างหรือเขียนไม่ดีก็ยึด CPU ไว้คนเดียวไม่ได้

`just prove 15` เห็นประมาณ `BBBBBAAAAAABBBBBB...` แต่ละช่วงยาวราว 5 ถึง 7 ตัว ขึ้นกับจังหวะของเครื่องจำลอง (ยังไม่ได้ลองบนบอร์ดจริง) เพราะได้รันครั้งละ 10 มิลลิวินาที และพิมพ์ทุก 2 มิลลิวินาที

### ลองแก้ดู

ใน `programs/15-scheduler.c` ให้แต่ละครั้งยาวขึ้น 10 เท่า

```diff
-    timer_again(100);
+    timer_again(10);
```

`just prove 15` (ในเครื่องจำลอง) จำนวนการสลับใน 2 วินาทีลดจากราว 160 ถึง 200 เหลือราว 20 และแต่ละช่วงยาวเกือบ 50 ตัว สลับถี่ทำให้ตอบสนองเร็ว แต่เสียเวลาเก็บและคืน register บ่อยขึ้น OS ทุกตัวต้องเลือกค่านี้ บรรทัดผลขึ้นต้นด้วย `WRONG` เพราะ `prove` ต้องการการสลับมากกว่า 50 ครั้ง ลองเสร็จแล้วใส่ `timer_again(100);` กลับ

### คำถาม

<details><summary>ถ้า a และ b เพิ่มตัวแปร global ตัวเดียวกันด้วย count++ ผลจะถูกไหม?</summary>

ไม่แน่นอน `count++` คืออ่าน บวก แล้วเขียน ถ้าถูกหยุดระหว่างอ่านกับเขียน อีก task บวกไปหลายครั้ง แล้วเรากลับมาเขียนค่าเก่าทับ ค่าที่บวกไปหาย ต้องปิด interrupt ช่วงสั้น ๆ หรือใช้คำสั่ง atomic (คำสั่งที่อ่านแล้วเขียนโดยไม่มีใครแทรกกลางได้) ปัญหานี้เรียกว่า race condition

</details>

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

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) และ [course/lessons](https://github.com/nat-build-with-oracle/egg-os/tree/main/course/lessons) แก้ที่นั่นครับ</sub>
