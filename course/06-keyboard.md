# บทที่ 6 Keyboard

Loop 1 Make it work · [← 5 Text console](05-text-console.md) · [สารบัญ](README.md) · [7 Shell →](07-shell.md)

[![บทที่ 6 Keyboard ทั้งบทในภาพเดียว](pictures/06-keyboard-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/06-keyboard.png)

<sub>กดที่ภาพเพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>

[![บทที่ 6 Keyboard: Overview และผัง](pictures/06-keyboard-1-overview.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/06-keyboard.png)

[![บทที่ 6 Keyboard: โค้ดจริงของแต่ละหัวข้อ](pictures/06-keyboard-2-code.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/06-keyboard.png)

## Overview

Loop 1 ใช้ keyboard ของคอมพิวเตอร์ ส่งตัวอักษรเข้าบอร์ดทาง UART  
`06-keyboard.S` ทำข้อ 6.1 ถึง 6.3 และส่งตัวอักษรกลับทาง UART ส่วนจอกับ line buffer อยู่ใน `07-shell.c`  
USB keyboard อยู่ในบทที่ 19 เพราะต้องมี USB driver ก่อน

- **6.1 UART RX**: ตัวอักษรเข้าทาง GPIO 15 แล้วเก็บใน RX FIFO
- **6.2 Polling**: ตรวจ RXFE จนมีข้อมูล แล้วอ่าน DR
- **6.3 Echo**: ส่งตัวอักษรที่รับได้กลับไปให้คนพิมพ์เห็น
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

## บทเรียน

เปิดไฟล์เหล่านี้ใน `programs/` ไว้ข้าง ๆ: `06-keyboard.S`, `line.h`

### Keyboard ตัวแรกคือคอมพิวเตอร์ของคุณ

USB keyboard ต้องใช้ driver (โค้ดที่สั่งอุปกรณ์ชนิดหนึ่ง) ที่ซับซ้อนกว่านี้มาก (บทที่ 19) ระหว่างนี้เราใช้ Terminal ของคอมพิวเตอร์ เมื่อกดปุ่ม Terminal ส่ง byte หนึ่งมาทางสาย UART เข้าที่ GPIO 15

โปรแกรมของบทนี้ `06-keyboard.S` รับ 1 byte แล้วส่งกลับทาง UART เท่านั้น ไม่เปิดจอ ไม่มี line buffer และ backspace ไม่ลบอะไร สามอย่างนี้อยู่ใน `line.h` กับ `screen.h` ลองได้ในบทที่ 7 ด้วย `just screen 7`

### รอ แล้วอ่าน

RX คือฝั่งรับ (receive) TX คือฝั่งส่ง (transmit) ตัวอักษรที่เข้ามารออยู่ใน RX FIFO บทที่ 3 ดู bit 5 ของ FR ก่อนส่ง บทนี้ดู bit 4 ของ FR ชื่อ RXFE (receive FIFO empty) ก่อนอ่าน ถ้าเป็น 1 แปลว่ายังไม่มีอะไร `tbnz` (กระโดดถ้า bit นั้นเป็น 1) วนกลับไปดูใหม่ พอเป็น 0 จึงอ่าน DR (data register)

DR เป็น register เดียวกับตอนส่ง อ่านคือรับ เขียนคือส่ง และการอ่านเอาตัวอักษรนั้นออกจาก FIFO ด้วย อ่านซ้ำจะได้ตัวถัดไป ไม่ใช่ตัวเดิม

ระหว่างรอ CPU ทำงานอื่นไม่ได้เลย บทที่ 14 แก้เรื่องนี้ด้วย interrupt

### Echo

ปุ่มที่กดไม่ได้ขึ้นจอเอง Terminal ส่งออกอย่างเดียว สิ่งที่คุณเห็นคือตัวอักษรที่ kernel ส่งกลับมา ใน `06-keyboard.S` เราส่งกลับทาง UART ส่วน `line.h` วาดบนจอด้วย `print_char`

### จากตัวอักษรเป็นบรรทัด

Shell ต้องการทั้งบรรทัด `read_line` จึงเก็บทีละตัวใน `line` ซึ่งเป็น buffer (ที่พักข้อมูลใน memory) และจัดการกรณีพิเศษ

- **Enter** ส่ง `\r` หรือ `\n` แล้วแต่ Terminal เราจึงรับทั้งสองแบบ แล้วปิดท้ายข้อความด้วย 0
- **Backspace** ส่ง 127 หรือ 8 เราลด `n` ลงหนึ่ง และลบบนจอ ถ้า `n` เป็น 0 อยู่แล้วต้องไม่ทำอะไร ไม่เช่นนั้นจะลบเครื่องหมาย `>` บนจอ และ `n` ซึ่งเป็นเลขไม่มีเครื่องหมาย จะวนจาก 0 เป็น 4,294,967,295 ทำให้ Enter ครั้งถัดไปเขียน 0 ไกลเกิน buffer
- **บรรทัดเต็ม** รับได้ไม่เกิน `room - 1` ตัว เก็บช่องสุดท้ายไว้ให้ 0

ข้อสุดท้ายสำคัญที่สุด ถ้าไม่ตรวจ คนพิมพ์ยาว ๆ จะเขียนทับตัวแปรอื่นของ kernel ความผิดแบบนี้เรียกว่า buffer overflow

### ลองแก้ดู

ใน `programs/06-keyboard.S` บวก 1 ให้ทุกตัวอักษรก่อนส่งกลับ

```diff
     ldr  w2, [x0]                   // DR: the key
+    add  w2, w2, #1
```

`just run 6` แล้วพิมพ์ `cat` จะเห็น `dbu` ในเครื่องจำลอง ตัวอักษรคือตัวเลข และสิ่งที่เห็นบนจอมาจาก kernel ไม่ได้มาจากปุ่ม

### คำถาม

<details><summary>กดปุ่มลูกศร แล้ว shell จะได้อะไร?</summary>

Terminal ส่งหลาย byte ต่อกัน เช่น 27, `[`, `A` `read_line` ทิ้ง 27 เพราะไม่อยู่ในช่วงที่พิมพ์ได้ แต่รับ `[A` เป็นตัวอักษรธรรมดา ถ้าอยากใช้ลูกศรได้ ต้องเขียนส่วนที่รู้จักชุดนี้เพิ่ม

</details>

## Code

### 6.1 UART RX

[programs/uart.inc:30](../programs/uart.inc#L30)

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

- [ ] `just run 6` พิมพ์บน keyboard แล้วเห็นตัวอักษรใน terminal
- [ ] `just screen 7` แก้ข้อความด้วย backspace ได้

---

[← 5 Text console](05-text-console.md) · [สารบัญ](README.md) · [7 Shell →](07-shell.md)

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) และ [course/lessons](https://github.com/nat-build-with-oracle/egg-os/tree/main/course/lessons) แก้ที่นั่นครับ</sub>
