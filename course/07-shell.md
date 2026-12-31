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

QEMU ไม่ใช้ไฟล์นี้ บนบอร์ดจริง firmware อ่านจาก SD card ก่อนโหลด kernel คำสั่ง just card 7 เตรียมไฟล์ทั้งหมดของการ์ดให้ ยังไม่มีใครลองบนบอร์ดจริง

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

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) แก้ที่นั่นครับ</sub>
