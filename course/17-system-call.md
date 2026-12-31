# บทที่ 17 System call

Loop 4 Kernel ขั้นลึก · [← 16 Memory management](16-memory-management.md) · [สารบัญ](README.md) · [18 I2C, SPI →](18-i2c-spi.md)

[![บทที่ 17 System call ทั้งบทในภาพเดียว](pictures/17-system-call-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/17-system-call.png)

<sub>กดที่ภาพเพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>

[![บทที่ 17 System call: Overview และผัง](pictures/17-system-call-1-overview.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/17-system-call.png)

[![บทที่ 17 System call: โค้ดจริงของแต่ละหัวข้อ](pictures/17-system-call-2-code.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/17-system-call.png)

## Overview

User program ทำงานที่ EL0 และขอให้ kernel ทำงานแทนผ่าน system call

- **17.1 User mode**: EL0 กับ EL1
- **17.2 SVC**: หมายเลข system call และ argument
- **17.3 Isolation**: user program เข้าถึง memory ของ kernel ไม่ได้

## Technical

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

## บทเรียน

ไฟล์ที่ควรเปิดข้างบทนี้ อยู่ใน `programs/` คือ `17-syscall.c`, `mmu.h`, `vectors.inc`

### โปรแกรมที่ kernel ไม่ต้องไว้ใจ

system call คือการที่โปรแกรมขอให้ kernel ทำงานแทน

โปรแกรมของผู้ใช้อาจผิดพลาดหรือตั้งใจทำผิด จึงให้รันที่ EL0 ซึ่งแก้ register ของระบบไม่ได้ และใช้ได้แค่ memory ที่ kernel เปิดให้ เมื่อต้องการสิ่งที่ทำเองไม่ได้ เช่น พิมพ์ข้อความ ต้องขอ kernel

### ลงไป EL0

วิธีเดียวกับบทที่ 14: ตั้ง stack ของโปรแกรม (`sp_el0`) คำสั่งแรก (`elr_el1`) และสถานะ (`spsr_el1` ที่บอก EL0) แล้ว `eret`

ก่อนนั้น kernel copy โปรแกรมไปที่ 0x200000 และเปิด bit `USER` ให้ก้อน 2 MB ก้อนนั้นก้อนเดียว คือ 0x200000 ถึง 0x3FFFFF stack เริ่มที่ 0x400000 และโตลง จึงอยู่ในก้อนเดียวกัน ที่เหลือทั้งหมดยังเป็นของ kernel

### SVC

`svc #0` ทำให้เกิด exception CPU ขึ้นมา EL1 ที่ช่อง +0x400 ของ vector table ผู้ขอวางข้อมูลใน register ตามข้อตกลง

- `x8` หมายเลข system call ที่นี่ 1 คือพิมพ์
- `x0` argument และเป็นที่รับคำตอบด้วย

`fault` ดูสาเหตุจาก `esr_el1` class 0x15 คือ SVC จึงทำตามคำขอ เขียนคำตอบลง `x[0]` ที่เก็บบน stack `load` คืนค่านั้นเข้า register แล้ว `eret` กลับไปคำสั่งถัดจาก `svc` โปรแกรมเห็นเหมือนเรียก function ธรรมดา

นี่คือทางที่โปรแกรมใน EL0 ใช้ขอ kernel โดยตั้งใจ interrupt และ fault (คำสั่งที่ทำไม่ได้) ก็พา CPU เข้า kernel เช่นกัน ทุกทางเข้าที่ vector table ซึ่ง kernel เป็นผู้กำหนด โปรแกรมเลือกเองไม่ได้ว่าจะเข้า EL1 ที่คำสั่งไหน

### ทดสอบกำแพง

หลังพิมพ์เสร็จ โปรแกรมลองอ่าน 0x80000 ซึ่งเป็นที่ของ kernel ผลคือ

```
hello from EL0
class 24 at 00080000
```

class 0x24 คือ data abort จากระดับที่ต่ำกว่า ต่างจาก 0x25 ในบทที่ 16 ที่เกิดใน kernel เอง kernel ยังทำงานอยู่และรู้ว่าใครทำอะไร OS จริงจะปิดโปรแกรมนั้นแล้วทำงานต่อ โปรแกรมของเราพิมพ์แล้วหยุด (ผลในเครื่องจำลอง)

กำแพงนี้ยังมีรู: ตารางของเรากันการอ่านเขียน แต่ไม่ได้ตั้ง bit UXN (bit 54) ที่ห้าม EL0 รันคำสั่ง โปรแกรมจึงกระโดดไปรันโค้ดของ kernel ได้ โค้ดนั้นรันที่ EL0 ไม่ได้สิทธิ์ของ kernel แต่ OS จริงต้องปิดด้วย

### ลองแก้ดู

ใน `programs/17-syscall.c` ให้โปรแกรมขอ system call ที่ไม่มี

```diff
-    " mov x8, #1\n"                                 // x8: which system call
+    " mov x8, #2\n"
```

`just run 17` ได้ `class 15 at 00000000` (ในเครื่องจำลอง) kernel ไม่รู้จักหมายเลข 2 จึงรายงานแล้วหยุด address ท้ายบรรทัดไม่มีความหมายสำหรับ SVC kernel ที่ดีกว่านี้ควรตอบ error กลับไปใน `x0` แล้วให้โปรแกรมทำงานต่อ ลองเขียนดูได้ ถ้าโปรแกรมทำงานต่อจริง จะเห็น `class 24 at 00080000` จากคำสั่งที่อ่าน kernel

ลองเสร็จแล้วใส่ `mov x8, #1` กลับ

### คำถาม

<details><summary>system call ของเรายังมีช่องโหว่ โปรแกรมหลอกให้ kernel พิมพ์ memory ของ kernel ได้อย่างไร?</summary>

ส่ง `x0` = 0x80000 `fault` เอาไปให้ `say` โดยไม่ตรวจ และ kernel อ่านที่นั่นได้ จึงพิมพ์ให้ kernel จริงต้องตรวจว่า address ทั้งช่วงเป็นของโปรแกรมนั้นก่อนใช้

</details>

## Code

### 17.1 User mode

[programs/17-syscall.c:35](../programs/17-syscall.c#L35)

```c
"msr sp_el0, %0\n"
"msr elr_el1, %1\n"
"msr spsr_el1, %2\n"
"eret" :: "r"(0x400000UL), "r"(0x200000UL), "r"(0x3C0UL));
```

`0x3C0UL` ใน SPSR คือ EL0 `eret` จึงลงไป EL0 เริ่มที่ `0x200000UL` ด้วย stack ของตัวเอง ที่ EL0 เขียน system register และ address ของอุปกรณ์ไม่ได้

### 17.2 SVC

[programs/17-syscall.c:8](../programs/17-syscall.c#L8)

```c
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

### 17.3 Isolation

[programs/17-syscall.c:10](../programs/17-syscall.c#L10)

```c
" mov x1, #0x80000\n"
" ldr w2, [x1]\n"
…
l2[1] |= USER;
```

`USER` เปิดให้ EL0 เฉพาะ 0x200000 ถึง 0x3FFFFF คำสั่ง `ldr w2, [x1]` อ่าน kernel ที่ `#0x80000` จึงเกิด data abort (class 24) โปรแกรมทดลองนี้ print แล้วหยุด

## รันดู

```
just prove 17          # build แล้วทดสอบในเครื่องจำลอง
just run 17         # เห็นผลใน Terminal หยุดด้วย Ctrl-A แล้ว X
```

## To do

- [ ] รัน user program ที่พิมพ์ข้อความผ่าน system call

---

[← 16 Memory management](16-memory-management.md) · [สารบัญ](README.md) · [18 I2C, SPI →](18-i2c-spi.md)

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) และ [course/lessons](https://github.com/nat-build-with-oracle/egg-os/tree/main/course/lessons) แก้ที่นั่นครับ</sub>
