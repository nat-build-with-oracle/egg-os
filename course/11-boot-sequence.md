# บทที่ 11 Boot sequence

Loop 3 Bootloader · [← 10 File command](10-file-command.md) · [สารบัญ](README.md) · [12 Bootloader →](12-bootloader.md)

[![บทที่ 11 Boot sequence ทั้งบทในภาพเดียว](pictures/11-boot-sequence-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/11-boot-sequence.png)

<sub>กดที่ภาพเพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>

[![บทที่ 11 Boot sequence: Overview และผัง](pictures/11-boot-sequence-1-overview.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/11-boot-sequence.png)

[![บทที่ 11 Boot sequence: โค้ดจริงของแต่ละหัวข้อ](pictures/11-boot-sequence-2-code.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/11-boot-sequence.png)

## Overview

ศึกษาทุกโปรแกรมที่รันก่อน kernel ตั้งแต่เปิดเครื่อง

- **11.1 Boot ROM**: โปรแกรมใน chip อ่าน bootcode.bin
- **11.2 start.elf**: อ่าน config.txt แล้วโหลด kernel
- **11.3 Exception level**: ระดับสิทธิ์ของ CPU ตอนเริ่ม kernel

## Technical

```
          power on
              │
              ▼
          boot ROM                11.1 Boot ROM
              │                       อยู่ใน chip แก้ไขไม่ได้
              │                       รันบน GPU, ARM ยังไม่ทำงาน
              ▼
        bootcode.bin                  รันใน cache 128 KB แล้วเปิดใช้ RAM
              │
              ▼
          start.elf               11.2 start.elf
              │                       อ่าน config.txt:
              │                       arm_64bit=1
              │                       kernel=kernel8.img
              │                       kernel_address=0x80000
              ▼
           armstub                    โปรแกรมแรกบน ARM เริ่มที่ EL3
              │                       ลงมาที่ EL2, core 1-3 รอ
              ▼
           _start                 11.3 Exception level
              │                       EL3 firmware, EL2 hypervisor
              │                       EL1 kernel, EL0 user program
              ▼
       CurrentEL = EL2                kernel ของเราเริ่มที่ EL2
```

## Code

### 11.1 Boot ROM

[programs/pi.py:199](../programs/pi.py#L199)

```python
FIRMWARE = ["bootcode.bin", "start.elf", "fixup.dat",
            "LICENCE.broadcom"]
```

boot ROM แก้ไขไม่ได้ เรากำหนดได้แค่ไฟล์ที่มันหา: `bootcode.bin` ใน partition แรกที่เป็น FAT32 แล้ว bootcode.bin หา `start.elf` ต่อ คำสั่ง just card นำไฟล์เหล่านี้จาก Raspberry Pi มาใส่ให้

### 11.2 start.elf

[programs/config.txt:2](../programs/config.txt#L2)

```
arm_64bit=1
kernel=kernel8.img
kernel_address=0x80000
```

start.elf อ่านไฟล์นี้: `arm_64bit=1` เริ่ม ARM แบบ 64 bit โหลด `kernel8.img` ไปที่ `0x80000` ถ้าไม่มีบรรทัดสุดท้าย firmware วาง kernel 64 bit ที่ 0x200000

### 11.3 Exception level

[programs/11-level.c:7](../programs/11-level.c#L7)

```c
__asm__("mrs %0, CurrentEL" : "=r"(level));
__asm__("adr %0, _start" : "=r"(first));
…
say("EL"); hex(level >> 2, 1);
```

`CurrentEL` เก็บระดับไว้ที่ bit 2-3 จึงเลื่อนขวา 2 ตำแหน่ง `adr` ให้ address ที่โปรแกรมอยู่จริง ในเครื่องจำลองได้ EL2 และ 0x80000

## รันดู

```
just prove 11          # build แล้วทดสอบในเครื่องจำลอง
just run 11         # เห็นผลใน Terminal หยุดด้วย Ctrl-A แล้ว X
```

## To do

- [ ] print ค่า CurrentEL และ address ของ _start บนบอร์ดจริง

---

[← 10 File command](10-file-command.md) · [สารบัญ](README.md) · [12 Bootloader →](12-bootloader.md)

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) แก้ที่นั่นครับ</sub>
