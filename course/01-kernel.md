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

## บทเรียน

เปิดไฟล์เหล่านี้ใน `programs/` ไว้ข้าง ๆ: `link.ld`, `01-kernel.S`, `start.S`

### ทำไมต้องเป็น 0x80000

ตอนเปิดเครื่อง CPU ยังไม่รู้จักไฟล์ firmware (โปรแกรมของผู้ผลิตที่รันก่อน kernel ของเรา) ของ Raspberry Pi เป็นผู้อ่าน `kernel8.img` จาก SD card วางลง RAM ที่ address 0x80000 แล้วสั่งให้ CPU เริ่มทำงานที่นั่น ไฟล์นี้ไม่มี header มีแต่คำสั่งกับข้อมูลของเรา ดังนั้น **4 byte แรกของไฟล์คือคำสั่งแรกที่ CPU รัน**

เลข 0x80000 ต้องตรงกันสองที่ ที่แรกคือ `link.ld` ซึ่งบอก linker (โปรแกรมที่รวมผลจาก compiler เป็นไฟล์เดียว และกำหนด address ให้) ว่าโปรแกรมจะอยู่ที่ไหน ที่สองคือ firmware ซึ่งวางไฟล์จริง ถ้าไม่ตรงกัน คำสั่งที่ใช้เลข address ที่ linker คำนวณไว้ตายตัว เช่น `ldr x0, =bss_start` จะชี้ผิดที่ QEMU ใช้ 0x80000 เอง ส่วนบอร์ดจริงเราสั่งไว้ใน `config.txt`

### Kernel ที่เล็กที่สุด

`01-kernel.S` มีคำสั่งเดียวคือ `b .` จุดหมายถึง address ของคำสั่งนี้เอง CPU จึง branch (กระโดดไปทำคำสั่งที่ address อื่น) กลับมาที่เดิมตลอดไป ฟังดูไม่มีประโยชน์ แต่ถ้าไม่มีคำสั่งนี้ CPU จะอ่าน byte ถัดไปใน RAM เป็นคำสั่ง ทั้งที่ตรงนั้นไม่ใช่โปรแกรม Kernel ไม่มีใครให้ return กลับไปหา จึงต้องจบด้วยการวนเสมอ

สั่ง `just prove 1` แล้วจะเห็น `pc = 0x80000, EL2` ในเครื่องจำลอง pc คือ address ของคำสั่งที่ CPU กำลังรัน ตรงกับที่เราต้องการ ส่วน EL2 คือระดับสิทธิ์ของ CPU อธิบายในบทที่ 11

`01-kernel.S` ไม่ได้ตั้ง stack และไม่เรียก `main` สองอย่างนี้อยู่ใน `start.S` ซึ่งโปรแกรมภาษา C ใช้ ตั้งแต่บทที่ 4 ข้อ To do เรื่อง stack และ `main()` จึงทำโดยอ่าน `start.S` ส่วนโค้ด 1.3 และ 1.4 ข้างล่างเป็นภาพล่วงหน้าจาก shell ของบทที่ 7

### อ่าน assembly พอให้เข้าใจ start.S

assembly หนึ่งบรรทัดคือหนึ่งคำสั่งของ CPU `x0` ถึง `x30` คือ register ช่องเก็บค่า 64 bit ในตัว CPU ชื่อ `w0` ถึง `w30` คือครึ่งล่าง 32 bit ของช่องเดียวกัน `sp` (stack pointer) เก็บ address ของยอด stack คำที่ลงท้ายด้วย `:` เช่น `wait:` คือ label ชื่อของ address ตรงนั้น

| คำสั่ง | ทำอะไร |
|---|---|
| `mrs x0, mpidr_el1` | อ่าน system register `mpidr_el1` มาใส่ `x0` |
| `and x0, x0, #3` | เก็บไว้แค่ 2 bit ล่าง |
| `cbnz x0, wait` | ถ้า `x0` ไม่เป็น 0 กระโดดไป `wait` |
| `ldr x0, =bss_start` | ใส่ address ของ `bss_start` ลง `x0` |
| `mov sp, x0` | copy ค่าจาก `x0` ไป `sp` |
| `cmp x0, x1` แล้ว `b.hs ready` | เทียบสองค่า ถ้า `x0` มากกว่าหรือเท่ากับ `x1` กระโดดไป `ready` |
| `str xzr, [x0], #8` | เขียน 0 ขนาด 8 byte ที่ address ใน `x0` แล้วบวก `x0` อีก 8 (`xzr` อ่านได้ 0 เสมอ) |
| `b zero` | กระโดดไป `zero` |
| `bl main` | เรียก function โดยจำ address ที่จะกลับมาไว้ใน `x30` |
| `wfe` | ให้ core พักรอ |

ส่วนระหว่าง `#ifdef HOME` กับ `#endif` ใช้กับ bootloader ในบทหลัง ตอนนี้ข้ามได้

### สามอย่างที่ต้องทำก่อนเรียกภาษา C

ภาษา C ถือว่ามีคนเตรียมเครื่องไว้ให้แล้ว ใน OS ทั่วไปคนนั้นคือ OS ที่นี่คือ `start.S`

1. **เลือก core เดียว** Raspberry Pi 3 มี 4 core และ `mpidr_el1` บอกว่าตอนนี้อยู่บน core ไหน ถ้าทุก core รัน `main` พร้อมกัน ทุกตัวจะเขียนตัวแปรและ stack เดียวกัน core 1 ถึง 3 จึงไปวนรอที่ `wfe` (คำสั่งให้ core พักรอ)
2. **ตั้ง stack** Function ภาษา C เก็บตัวแปรและ address ที่จะ return บน stack จึงต้องตั้ง `sp` ก่อน stack โตจาก address สูงไปต่ำ เราตั้ง `sp` = 0x80000 มันจึงโตลงไปใต้ kernel ไม่ทับโค้ด
3. **ล้าง .bss** ตัวแปร global ที่ไม่ได้กำหนดค่าต้องเริ่มที่ 0 linker เก็บตัวแปรเหล่านี้ไว้ใน .bss และไม่ใส่ลงไฟล์ เพราะจะเป็น 0 ล้วน ๆ RAM ตรงนั้นมีค่าอะไรอยู่ก็ได้ เราจึงเขียน 0 เอง บทที่ 11 ทดลองให้เห็นว่าถ้าไม่ล้างจะเกิดอะไร

จากนั้น `bl main` เรียกภาษา C ถ้า `main` return กลับมา CPU จะตกลงไปที่ `wait` และหยุดรอที่นั่น

### ลองแก้ดู

ใน `programs/01-kernel.S` เปลี่ยนจากวนอยู่กับที่ เป็นนับเลขไปเรื่อย ๆ

```diff
-    b   .
+    add  x0, x0, #1
+    b    _start
```

`just prove 1` จะบอกว่า WRONG เพราะไฟล์ไม่ใช่ 4 byte แล้ว แต่เป็น 8 ดูที่ pc ในเครื่องจำลอง: ได้ 0x80000 หรือ 0x80004 แล้วแต่จังหวะที่ถาม เพราะ CPU สลับอยู่ระหว่างสองคำสั่งนี้

### คำถาม

<details><summary>ถ้าสลับลำดับ คือเรียก main ก่อนตั้ง sp จะเกิดอะไรขึ้น?</summary>

คำสั่งแรก ๆ ของ `main` มักเก็บ register (ที่เก็บค่าภายใน CPU) ลง stack `sp` ยังไม่ได้ตั้ง จึงเขียนลง address ที่เราไม่รู้ อาจทับอะไรก็ได้ หรือเป็น address ที่ไม่มี RAM

</details>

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

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) และ [course/lessons](https://github.com/nat-build-with-oracle/egg-os/tree/main/course/lessons) แก้ที่นั่นครับ</sub>
