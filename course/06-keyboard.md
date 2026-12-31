# บทที่ 6 Keyboard

Loop 1 Make it work · [← 5 Text console](05-text-console.md) · [สารบัญ](README.md) · [7 Shell →](07-shell.md)

[![บทที่ 6 Keyboard ทั้งบทในภาพเดียว](pictures/06-keyboard-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/06-keyboard.png)

<sub>กดที่ภาพเพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>

[![บทที่ 6 Keyboard: Overview และผัง](pictures/06-keyboard-1-overview.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/06-keyboard.png)

[![บทที่ 6 Keyboard: โค้ดจริงของแต่ละหัวข้อ](pictures/06-keyboard-2-code.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/06-keyboard.png)

## Overview

Loop 1 ใช้ keyboard ของคอมพิวเตอร์ ส่งตัวอักษรเข้าบอร์ดทาง UART  
USB keyboard อยู่ในบทที่ 19 เพราะต้องมี interrupt และ USB driver ก่อน

- **6.1 UART RX**: ตัวอักษรเข้าทาง GPIO 15 แล้วเก็บใน RX FIFO
- **6.2 Polling**: ตรวจ RXFE จนมีข้อมูล แล้วอ่าน DR
- **6.3 Echo**: print ตัวอักษรที่รับได้บนจอ
- **6.4 Line buffer**: เก็บทั้งบรรทัด, backspace, Enter

## Technical

```
          keyboard                6.1 UART RX
              │                       คอมพิวเตอร์ส่งตัวอักษรเข้า GPIO 15
              ▼
     ┌─────────────────┐
     │ RX FIFO         │              เก็บได้ 16 ตัวอักษร
     └────────┬────────┘              เต็มแล้วตัวถัดไปหาย (overrun)
              │
  ┌──────────►│
  │           ▼
  │        read FR                6.2 Polling
  │           │                       RXFE = 1 คือยังไม่มีข้อมูล
  └── 1 ─── RXFE
              │ 0
              ▼
           read DR                    ได้ตัวอักษร 1 ตัว
              │
              ▼
            print                 6.3 Echo
              │                       วาดตัวอักษรบนจอ (บทที่ 5)
              ▼
     ┌─────────────────┐
     │ h e l p         │          6.4 Line buffer
     └────────┬────────┘              backspace ลบ 1 ตัว
              │ Enter                 Enter ส่งทั้งบรรทัดให้บทที่ 7
              ▼
           "help"
```

## Code

### 6.1 UART RX

[programs/uart.inc:18](../programs/uart.inc#L18)

```asm
mov  w1, #0x70
str  w1, [x0, #0x2C]
mov  w1, #0x301
str  w1, [x0, #0x30]
```

`#0x70` เขียนลง LCRH: ข้อมูล 8 bit และเปิด FIFO `#0x301` เขียนลง CR: เปิด UART ทั้งส่งและรับ จากนั้นตัวอักษรที่เข้ามาถูกเก็บใน RX FIFO เอง

### 6.2 Polling

[programs/line.h:2](../programs/line.h#L2)

```c
static char key(void) {
    while (REG(UART + 0x18) & 1 << 4) {}
    return REG(UART);
}
```

`1 << 4` คือ RXFE ใน FR เป็น 1 เมื่อ FIFO ว่าง จึงวนรอ พอเป็น 0 `return REG(UART)` อ่าน DR ได้ตัวอักษรที่มาก่อนออกมา 1 ตัว

### 6.3 Echo

[programs/line.h:12](../programs/line.h#L12)

```c
{ line[n++] = c; print_char(c); }
```

เก็บตัวอักษรลง `line` แล้ว `print_char` วาดบนจอทันที สิ่งที่เห็นบนจอจึงมาจาก kernel ไม่ใช่จาก terminal ของคอมพิวเตอร์

### 6.4 Line buffer

[programs/line.h:10](../programs/line.h#L10)

```c
if (c == '\r' || c == '\n') break;
if (c == 127 || c == '\b') { if (n) { n--; print("\b"); } }
…
line[n] = 0;
```

Enter ออกจาก loop backspace (`127`) ลด n ลง 1 ด้วย `n--` และลบบนจอ ปิดท้ายด้วย 0 เพื่อบอกจุดจบของข้อความ

## รันดู

```
just prove 6          # build แล้วทดสอบในเครื่องจำลอง
just run 6          # เห็นผลใน Terminal หยุดด้วย Ctrl-A แล้ว X
```

## To do

- [ ] พิมพ์บน keyboard แล้วเห็นตัวอักษรบนจอ
- [ ] แก้ข้อความด้วย backspace ได้

---

[← 5 Text console](05-text-console.md) · [สารบัญ](README.md) · [7 Shell →](07-shell.md)

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) แก้ที่นั่นครับ</sub>
