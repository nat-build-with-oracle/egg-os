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
        │ eret   end task             kernel จบ task นั้น OS ทำงานต่อ
        ▼
     x0 = 0                           กลับไป EL0 ทำคำสั่งถัดไป
```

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

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) แก้ที่นั่นครับ</sub>
