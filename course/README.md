# สร้าง Operating System ของตัวเอง

[![หลักสูตรทั้ง 20 บทในภาพเดียว](../pictures/course.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/course.png)

<sub>กดที่ภาพไหนก็ได้ในหน้านี้เพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>

Raspberry Pi 3 A+ · AArch64 · C และ assembly

> **ยังไม่เสร็จครับ** บทที่ 1 ถึง 19 มีบทเรียน ผัง และโค้ดที่รันได้ในเครื่องจำลอง บทที่ 20 Network ยังไม่มีโค้ดและบทเรียน ระบบก่อนหน้านี้ของเรารันบนบอร์ดจริงแล้ว แต่โปรแกรมของบทเรียนยังไม่ได้ลองบนบอร์ด อยากช่วยเขียนหรือช่วยตรวจ ดูที่ [CONTRIBUTING](../CONTRIBUTING.md)

## Loop 1 Make it work

ท้าย loop ได้ OS v1: boot แล้วพิมพ์คำสั่งได้ เห็นผลบนจอ

| บท | เนื้อหา |
|---|---|
| [1 Kernel](01-kernel.md) | Firmware, _start, main(), Main loop |
| [2 GPIO register](02-gpio-register.md) | Register, Function select, Set และ clear, Level |
| [3 Bus](03-bus.md) | Memory-mapped I/O, ชนิดของ bus, ALT function, UART |
| [4 Framebuffer](04-framebuffer.md) | Mailbox, Framebuffer, Pixel, การวาด |
| [5 Text console](05-text-console.md) | Glyph, draw_char, Cursor, Scroll |
| [6 Keyboard](06-keyboard.md) | UART RX, Polling, Echo, Line buffer |
| [7 Shell](07-shell.md) | Prompt, Parser, Command table, บอร์ดจริง |

```
        ลำดับ                  Overview
                                Technical

        power on
          │
          ▼
    1   Kernel                โปรแกรมแรกที่เราเขียนเอง
          │                     _start ที่ 0x80000, sp, main()
          ▼
    2   GPIO register         สั่งไฟบนบอร์ดให้ติดและดับ
          │                     GPFSEL2, GPSET0, GPCLR0
          ▼
    3   Bus                   ส่งข้อความออกไปที่คอมพิวเตอร์
          │                     GPIO 14, 15 เป็น ALT0, UART DR
          ▼
    4   Framebuffer           ได้ภาพบนจอ
          │                     mailbox channel 8, base, pitch
          ▼
    5   Text console          print ตัวอักษรบนจอ
          │                     glyph 8 x 8, cursor, scroll
          ▼
 ┌────► prompt >
 │        │
 │        ▼
 │  6   Keyboard              พิมพ์แล้วเห็นบนจอ
 │        │                     UART RXFE, DR, line buffer
 │        ▼
 │  7   Shell                 พิมพ์คำสั่งแล้ว OS ทำตาม
 │        │                     parser, command table, print ผล
 └────────┘
```

[![Loop 1 Make it work](pictures/loop-1-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/loop-1.png)

**[บทที่ 1 Kernel](01-kernel.md)**

[![บทที่ 1 Kernel](pictures/01-kernel-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/01-kernel.png)

**[บทที่ 2 GPIO register](02-gpio-register.md)**

[![บทที่ 2 GPIO register](pictures/02-gpio-register-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/02-gpio-register.png)

**[บทที่ 3 Bus](03-bus.md)**

[![บทที่ 3 Bus](pictures/03-bus-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/03-bus.png)

**[บทที่ 4 Framebuffer](04-framebuffer.md)**

[![บทที่ 4 Framebuffer](pictures/04-framebuffer-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/04-framebuffer.png)

**[บทที่ 5 Text console](05-text-console.md)**

[![บทที่ 5 Text console](pictures/05-text-console-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/05-text-console.png)

**[บทที่ 6 Keyboard](06-keyboard.md)**

[![บทที่ 6 Keyboard](pictures/06-keyboard-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/06-keyboard.png)

**[บทที่ 7 Shell](07-shell.md)**

[![บทที่ 7 Shell](pictures/07-shell-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/07-shell.png)

## Loop 2 File system

ท้าย loop ได้ OS v2: บันทึกข้อมูลได้ และยังอยู่หลังปิดเครื่อง

| บท | เนื้อหา |
|---|---|
| [8 SD card](08-sd-card.md) | Initialize, Read block, Write block |
| [9 FAT32](09-fat32.md) | Partition table, Boot sector, Directory entry, Cluster chain |
| [10 File command](10-file-command.md) | ls, cat, write |

```
        ลำดับ                  Overview
                                Technical

         OS v1
          │
          ▼
    8   SD card               อ่านและเขียนข้อมูลบน card
          │                     block 512 byte, CMD17, CMD24
          ▼
    9   FAT32                 หาไฟล์จากชื่อ
          │                     MBR, directory entry, cluster chain
          ▼
 ┌────► prompt >
 │        │
 │        ▼
 │ 10   File command          บันทึกข้อความ ปิดเครื่อง แล้วเปิดอ่านได้
 │        │                     ls, cat, write
 └────────┘
```

[![Loop 2 File system](pictures/loop-2-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/loop-2.png)

**[บทที่ 8 SD card](08-sd-card.md)**

[![บทที่ 8 SD card](pictures/08-sd-card-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/08-sd-card.png)

**[บทที่ 9 FAT32](09-fat32.md)**

[![บทที่ 9 FAT32](pictures/09-fat32-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/09-fat32.png)

**[บทที่ 10 File command](10-file-command.md)**

[![บทที่ 10 File command](pictures/10-file-command-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/10-file-command.png)

## Loop 3 Bootloader

ท้าย loop ได้ OS v3: เปลี่ยน kernel ได้จากไฟล์ และกลับไปใช้ตัวเดิมได้

| บท | เนื้อหา |
|---|---|
| [11 Boot sequence](11-boot-sequence.md) | Boot ROM, start.elf, Exception level |
| [12 Bootloader](12-bootloader.md) | Relocation, Load, Check, Jump |
| [13 Boot menu](13-boot-menu.md) | Menu, Kernel A กับ B, Watchdog |

```
        ลำดับ                  Overview
                                Technical

         OS v2
          │
          ▼
   11   Boot sequence         รู้ว่าโปรแกรมใดรันก่อน kernel
          │                     boot ROM, bootcode.bin, start.elf
          ▼
 ┌────► reset
 │        │
 │        ▼
 │ 12   Bootloader            โหลด kernel จากไฟล์
 │        │                     FAT32, checksum, jump
 │        ▼
 │ 13   Boot menu             เลือก kernel และกลับไปใช้ตัวเดิมได้
 │        │                     kernel A กับ B, watchdog
 │        ▼
 │      kernel                kernel ค้าง: watchdog สั่ง reset
 └────────┘
```

[![Loop 3 Bootloader](pictures/loop-3-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/loop-3.png)

**[บทที่ 11 Boot sequence](11-boot-sequence.md)**

[![บทที่ 11 Boot sequence](pictures/11-boot-sequence-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/11-boot-sequence.png)

**[บทที่ 12 Bootloader](12-bootloader.md)**

[![บทที่ 12 Bootloader](pictures/12-bootloader-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/12-bootloader.png)

**[บทที่ 13 Boot menu](13-boot-menu.md)**

[![บทที่ 13 Boot menu](pictures/13-boot-menu-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/13-boot-menu.png)

## Loop 4 Kernel ขั้นลึก

ท้าย loop ได้ OS v4: หลายโปรแกรมทำงานพร้อมกัน

| บท | เนื้อหา |
|---|---|
| [14 Interrupt](14-interrupt.md) | Exception level, Vector table, Timer IRQ, UART IRQ |
| [15 Scheduler](15-scheduler.md) | Task, Context switch, Preemption |
| [16 Memory management](16-memory-management.md) | Page allocator, Page table, MMU |
| [17 System call](17-system-call.md) | User mode, SVC, Isolation |

```
        ลำดับ                  Overview
                                Technical

         OS v3
          │
          ▼
 ┌────► timer IRQ
 │        │
 │        ▼
 │ 14   Interrupt             ทำงานอื่นได้ระหว่างรอ keyboard
 │        │                     EL1, vector table, timer
 │        ▼
 │ 15   Scheduler             หลาย task สลับกันทำงาน
 │        │                     context switch, round-robin
 │        ▼
 │ 16   Memory management     แต่ละ task มี memory ของตัวเอง
 │        │                     page table, MMU, cache
 │        ▼
 │ 17   System call           โปรแกรมขอให้ kernel ทำงานแทน
 │        │                     EL0, SVC
 └────────┘
```

[![Loop 4 Kernel ขั้นลึก](pictures/loop-4-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/loop-4.png)

**[บทที่ 14 Interrupt](14-interrupt.md)**

[![บทที่ 14 Interrupt](pictures/14-interrupt-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/14-interrupt.png)

**[บทที่ 15 Scheduler](15-scheduler.md)**

[![บทที่ 15 Scheduler](pictures/15-scheduler-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/15-scheduler.png)

**[บทที่ 16 Memory management](16-memory-management.md)**

[![บทที่ 16 Memory management](pictures/16-memory-management-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/16-memory-management.png)

**[บทที่ 17 System call](17-system-call.md)**

[![บทที่ 17 System call](pictures/17-system-call-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/17-system-call.png)

## Loop 5 Bus และอุปกรณ์

ท้าย loop ได้ OS v5: ต่อ USB keyboard กับบอร์ดโดยตรง และโหลด kernel ผ่าน LAN

| บท | เนื้อหา |
|---|---|
| [18 I2C, SPI](18-i2c-spi.md) | I2C, SPI, Driver |
| [19 USB](19-usb.md) | Host controller, Enumeration, HID |
| [20 Network](20-network.md) | USB LAN adapter, Protocol, Network boot |

```
        ลำดับ                  Overview
                                Technical

         OS v4
          │
          ▼
   18   I2C, SPI              อ่าน sensor
          │                     clock, address, chip select
          ▼
   19   USB                   ต่อ keyboard กับบอร์ดโดยตรง
          │                     DWC2, enumeration, HID report
          ▼
 ┌────► reset
 │        │
 │        ▼
 │ 20   Network               โหลด kernel ใหม่ผ่าน LAN
 │        │                     USB LAN, DHCP, HTTP
 │        ▼
 │      OS v5
 └────────┘
```

[![Loop 5 Bus และอุปกรณ์](pictures/loop-5-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/loop-5.png)

**[บทที่ 18 I2C, SPI](18-i2c-spi.md)**

[![บทที่ 18 I2C, SPI](pictures/18-i2c-spi-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/18-i2c-spi.png)

**[บทที่ 19 USB](19-usb.md)**

[![บทที่ 19 USB](pictures/19-usb-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/19-usb.png)

**[บทที่ 20 Network](20-network.md)**

[![บทที่ 20 Network](pictures/20-network-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/20-network.png)
