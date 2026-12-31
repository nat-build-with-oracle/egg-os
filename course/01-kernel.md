# บทที่ 1 Kernel

Loop 1 Make it work · [สารบัญ](README.md) · [2 GPIO register →](02-gpio-register.md)

[![บทที่ 1 Kernel ทั้งบทในภาพเดียว](pictures/01-kernel-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/01-kernel.png)

<sub>กดที่ภาพเพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>

[![บทที่ 1 Kernel: Overview และผัง](pictures/01-kernel-1-overview.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/01-kernel.png)

[![บทที่ 1 Kernel: โค้ดจริงของแต่ละหัวข้อ](pictures/01-kernel-2-code.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/01-kernel.png)

## Overview

Kernel คือโปรแกรมแรกที่ CPU รันหลังจาก firmware และเป็นโปรแกรมที่สั่ง hardware ทั้งหมด  
Kernel ที่เล็กที่สุดมี 1 คำสั่ง ขนาด 4 byte บทต่อไปเพิ่มความสามารถทีละส่วนใน kernel ตัวเดิม

- **1.1 Firmware**: โหลด kernel8.img จาก SD card ไปที่ 0x80000
- **1.2 _start**: คำสั่งแรกของ kernel, เลือก core 0, ตั้ง sp, ล้าง .bss
- **1.3 main()**: เตรียม hardware ทีละส่วน
- **1.4 Main loop**: input, process, output วนซ้ำ ไม่ return

## Technical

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

## Code

### 1.1 Firmware

[programs/link.ld:3](../programs/link.ld#L3)

```
. = 0x80000;
.text : { KEEP(*(.text.start)) *(.text*) }
```

`0x80000` คือ address ที่ linker ใช้คำนวณทุก address ใน kernel จึงต้องตรงกับที่ firmware วางไฟล์จริง `.text.start` อยู่ก่อนส่วนอื่น คำสั่งแรกของไฟล์จึงเป็น _start

### 1.2 _start

[programs/start.S:4](../programs/start.S#L4)

```asm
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

### 1.3 main()

[programs/07-shell.c:13](../programs/07-shell.c#L13)

```c
void main(void) {
    uart_on();
    screen_on();
    print("OS v1\n");
    shell(table);
}
```

เปิด hardware ทีละส่วนตามลำดับ: `uart_on` (บทที่ 3) แล้ว `screen_on` (บทที่ 4) หลังจากนั้นจึง `print` ได้ ส่วน `shell` ไม่ return

### 1.4 Main loop

[programs/shell.h:18](../programs/shell.h#L18)

```c
for (;;) {
    print("> ");
    read_line(line, sizeof line);
    run(line);
}
```

`for (;;)` วนไม่สิ้นสุด: `read_line` คือ input `run` คือ process กับ output kernel จึงไม่จบการทำงาน

## รันดู

```
just prove 1          # build แล้วทดสอบในเครื่องจำลอง
just run 1          # เห็นผลใน Terminal หยุดด้วย Ctrl-A แล้ว X
```

## To do

- [ ] รัน kernel ที่มี 1 คำสั่ง (b .) บน QEMU แล้วตรวจว่า pc = 0x80000
- [ ] ตั้ง stack แล้วเรียก main() ภาษา C

---

[สารบัญ](README.md) · [2 GPIO register →](02-gpio-register.md)

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) แก้ที่นั่นครับ</sub>
