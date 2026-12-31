# บทที่ 7 Shell

Loop 1 Make it work · [← 6 Keyboard](06-keyboard.md) · [สารบัญ](README.md) · [8 SD card →](08-sd-card.md)

[![บทที่ 7 Shell ทั้งบทในภาพเดียว](pictures/07-shell-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/07-shell.png)

<sub>กดที่ภาพเพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>

[![บทที่ 7 Shell: Overview และผัง](pictures/07-shell-1-overview.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/07-shell.png)

[![บทที่ 7 Shell: โค้ดจริงของแต่ละหัวข้อ](pictures/07-shell-2-code.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/07-shell.png)

## Overview

รวมทุกส่วนเป็น OS v1: boot, รับคำสั่ง, ทำงาน, แสดงผล แล้วรอคำสั่งถัดไป

- **7.1 Prompt**: แสดง > แล้วรอ 1 บรรทัด
- **7.2 Parser**: แยก command กับ argument
- **7.3 Command table**: ชื่อ command คู่กับ function
- **7.4 บอร์ดจริง**: SD card, จอ HDMI และสาย USB-UART

## Technical

```
             boot                     บทที่ 1 ถึง 5
              │
  ┌──────────►│
  │           ▼
  │       prompt >                7.1 Prompt
  │           │                       รอรับ 1 บรรทัด (บทที่ 6)
  │           ▼
  │       "echo hi"               7.2 Parser
  │           │                       แยกที่ช่องว่าง
  │      ┌────┴────┐
  │      ▼         ▼
  │     echo       hi                 command, argument
  │      │         │
  │      └────┬────┘
  │           ▼
  │  ┌─────────────────┐
  │  │ help            │          7.3 Command table
  │  │ clear           │              ชื่อ command คู่กับ function
  │  │ echo            │
  │  └────────┬────────┘
  │           ▼
  │        print hi                   ผลขึ้นบนจอ
  └───────────┘

            QEMU                  7.4 บอร์ดจริง
              │                       ผ่านบน QEMU ก่อน
              ▼
           SD card                    firmware, config.txt, kernel8.img
              │
              ▼
      Raspberry Pi 3 A+               จอ HDMI, สาย USB-UART 3.3 V
```

## บทเรียน

เปิดไฟล์เหล่านี้ใน `programs/` ไว้ข้าง ๆ: `07-shell.c`, `shell.h`, `line.h`

### OS v1

บทนี้ไม่มี hardware ใหม่ เป็นการรวมสิ่งที่มีเป็นโปรแกรมที่ใช้งานได้ ลองก่อนอ่านในเครื่องจำลอง: `just screen 7` แล้วพิมพ์ `help` ใน Terminal จะได้ `help, clear, echo`

`main` เปิด UART เปิดจอ พิมพ์ชื่อ แล้วเข้า `shell` ซึ่งไม่ return

### วงของ shell

```c
for (;;) { print("> "); read_line(line, sizeof line); run(line); }
```

สามคำสั่งนี้คือ main loop จากบทที่ 1: รับ ทำ แสดง OS ที่มีหน้าต่างก็มีวงแบบนี้ แต่รับเหตุการณ์ได้หลายชนิดกว่า

### Parser

`run` เดินไปจนเจอช่องว่างตัวแรก แล้วเขียน 0 ทับ `echo hi` จึงกลายเป็นข้อความสองชิ้นใน memory เดิม คือ `echo` กับ `hi` ไม่ต้องจองที่เพิ่ม ซึ่งดี เพราะเรายังไม่มี `malloc` (function ของ library ที่จอง memory ระหว่างรัน)

### Command table

ชื่อคำสั่งอยู่คู่กับ function pointer (ตัวแปรที่เก็บ address ของ function) ในตาราง แต่ละแถวเป็น `struct` นี้จาก `shell.h`

```c
struct command { const char *name; void (*run)(char *argument); };
```

ช่องที่สองคือ address ของ function ที่รับ `argument` และไม่ return ค่า `run` เทียบชื่อทีละแถว เจอแล้วเรียก function นั้น แถวสุดท้ายไม่มีชื่อ ใช้บอกว่าจบ

ข้อดีคือเพิ่มคำสั่งได้โดยไม่แก้ shell และ `help` พิมพ์จากตารางเดียวกัน จึงไม่มีทางลืมปรับ บทที่ 10 ใช้ `shell.h` ไฟล์เดิม แต่ส่งตารางที่ยาวกว่าให้

`same` เขียนเอง เพราะไม่มี library ไม่มี `strcmp` ให้ใช้ ทุกอย่างที่ `print` หรือเทียบได้มาจากโค้ดใน folder นี้

### ลองแก้ดู

เพิ่มคำสั่งของคุณเองใน `programs/07-shell.c`

```diff
+static void about(char *_) { print("my own kernel\n"); }
+
 static const struct command table[] = {
     { "help", help },
     { "clear", clear_screen },
     { "echo", echo },
+    { "about", about },
```

`just screen 7` แล้วพิมพ์ `about` จะเห็น `my own kernel` ในเครื่องจำลอง พิมพ์ `help` ด้วย ชื่อใหม่อยู่ในรายการแล้ว (`just prove 7` ในเครื่องจำลองจะบอกว่า WRONG เพราะมันรอรายการเดิม)

### ไปบอร์ดจริง

`just card 7` สร้าง folder `programs/.work/card-07-shell` ที่มี firmware, `config.txt` และ `kernel8.img` แล้วพิมพ์ที่อยู่ของ folder ออกมา ครั้งแรกต้องต่อ internet เพื่อ download firmware copy ทุกไฟล์ใน folder ลง SD card ที่แบ่ง partition แบบ MBR และ format เป็น FAT32 ต่อจอ HDMI และสาย USB-UART แบบ 3.3 V ที่ GPIO 14, 15 และ GND (สายดิน) เปิดโปรแกรม terminal บนคอมพิวเตอร์ที่ 115200 baud ก่อนเปิดบอร์ด **โปรแกรมนี้เริ่มบนบอร์ดจริงแล้ว (on the real board) โดยโหลดผ่านสาย LAN เมื่อวันที่ 31 ธันวาคม 2026 ไม่ได้บันทึกภาพจอ และการ์ดชุดนี้ยังไม่ได้ลอง** ถ้าคุณลอง [บอกเราด้วยว่าเห็นอะไร](https://github.com/nat-build-with-oracle/egg-os/issues/1) ใช้การ์ดที่ไม่มีข้อมูลสำคัญ

### คำถาม

<details><summary>พิมพ์คำสั่งที่ขึ้นต้นด้วยช่องว่าง เช่น " help" จะเกิดอะไร?</summary>

ไม่มีอะไรเกิดขึ้น parser เจอช่องว่างที่ตัวแรกทันที ชื่อคำสั่งจึงว่าง ไม่ตรงกับแถวไหน และ `if (*line)` ไม่พิมพ์อะไรเมื่อชื่อว่าง จะแก้ให้ข้ามช่องว่างข้างหน้าก็ทำได้ใน `run`

</details>

## Code

### 7.1 Prompt

[programs/shell.h:16](../programs/shell.h#L16)

```c
static char line[COLUMNS];
commands = known;
for (;;) { print("> "); read_line(line, sizeof line);
           run(line); }
```

`print` แสดง prompt แล้ว `read_line` ไม่ return จนกว่าจะกด Enter ความยาวไม่เกิน 1 แถวของจอ (`COLUMNS`)

### 7.2 Parser

[programs/shell.h:8](../programs/shell.h#L8)

```c
char *argument = line;
while (*argument && *argument != ' ') argument++;
if (*argument) *argument++ = 0;
```

เลื่อน `argument` จนเจอช่องว่าง แล้วเขียน 0 ทับ "echo hi" จึงกลายเป็น 2 ข้อความใน memory เดิม: `line` คือ command `argument` คือส่วนที่เหลือ

### 7.3 Command table

[programs/07-shell.c:7](../programs/07-shell.c#L7)

```c
static const struct command table[] = {
    { "help", help },
    { "clear", clear_screen },
    { "echo", echo },
    { 0 } };
```

แต่ละแถวคือชื่อกับ address ของ function run() ใน shell.h เทียบชื่อทีละแถว ตรงแล้วเรียก function นั้น เพิ่ม command ใหม่คือเพิ่ม 1 แถว

### 7.4 บอร์ดจริง

[programs/config.txt:2](../programs/config.txt#L2)

```
arm_64bit=1
kernel=kernel8.img
kernel_address=0x80000
```

QEMU ไม่ใช้ไฟล์นี้ บนบอร์ดจริง firmware อ่านจาก SD card ก่อนโหลด kernel คำสั่ง just card 7 เตรียมไฟล์ทั้งหมดของการ์ดให้ การ์ดชุดนี้ยังไม่ได้ลองบนบอร์ดจริง

## รันดู

```
just prove 7          # build แล้วทดสอบในเครื่องจำลอง
just screen 7       # เปิดจอเป็นหน้าต่าง พิมพ์ใน Terminal
```

## To do

- [ ] ใช้ help, clear, echo ได้บน QEMU
- [ ] boot บน Raspberry Pi 3 A+ แล้วใช้คำสั่งเดียวกันได้

---

[← 6 Keyboard](06-keyboard.md) · [สารบัญ](README.md) · [8 SD card →](08-sd-card.md)

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) และ [course/lessons](https://github.com/nat-build-with-oracle/egg-os/tree/main/course/lessons) แก้ที่นั่นครับ</sub>
