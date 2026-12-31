# Egg OS 🥚

**[เปิดหน้าเว็บ: เลื่อนเวลาย้อนดูว่าเรามาถึงตรงนี้ได้อย่างไร](https://nat-build-with-oracle.github.io/egg-os/)**

**เขียนระบบปฏิบัติการเองบน Raspberry Pi 3 ตั้งแต่คำสั่งแรก ไม่มี Linux ไม่ใช้ library**
หลักสูตรภาษาไทย 20 บท พร้อมโปรแกรมเล็กที่รันได้จริงในทุกหัวข้อ

*An operating system for the Raspberry Pi 3, written from its first instruction: no Linux, no library. A course in Thai with small programs that run. [In English](#in-english)*

![จอของ Egg OS ในเครื่องจำลอง: ls, write note.txt แล้ว cat note.txt](pictures/os-v2.png)

ภาพนี้มาจากจอของ Raspberry Pi 3 A+ จำลอง (QEMU) ที่รัน `programs/10-files.c`: kernel ของเราเขียนไฟล์ลง SD card แล้วอ่านกลับ คอมพิวเตอร์ทั่วไปเปิดไฟล์เดียวกันนี้ได้

![First light: ไข่ แตก แล้วเป็นลูกเจี๊ยบ](pictures/story/2-first-light.jpg)

ทำไมชื่อไข่ และเรามาถึงตรงนี้ได้อย่างไร: **[Egg OS มาจากไหน](STORY.md)**

ระบบอื่นที่เราทำ ทั้ง 16 ตัว พร้อมภาพ ขั้นตอน และ source code: **[ซอฟต์แวร์ทั้งหมดของเรา](STORY.md#ซอฟต์แวร์ทั้งหมดของเรา)**

## ตอนนี้มีอะไรแล้ว

| ส่วน | ทำอะไรได้ | โค้ด |
|---|---|---|
| Kernel | เริ่มที่ 0x80000, ลงจาก EL2 ไป EL1, รับ system call จาก EL0 | [start.S](programs/start.S), [17-syscall.c](programs/17-syscall.c) |
| Memory | จัดสรร page 4 KB, page table, เปิด MMU และ cache | [mmu.h](programs/mmu.h), [16-mmu.c](programs/16-mmu.c) |
| Scheduler | timer interrupt สลับ 2 task ที่ไม่ยอมหยุดเอง | [15-scheduler.c](programs/15-scheduler.c) |
| Driver | UART, framebuffer, SD card, USB keyboard, I2C, SPI | [screen.h](programs/screen.h), [sd.h](programs/sd.h), [19-usb.c](programs/19-usb.c) |
| File system | FAT32 อ่านและเขียน | [fat.h](programs/fat.h) |
| Shell | help, clear, echo, ls, cat, write | [shell.h](programs/shell.h), [10-files.c](programs/10-files.c) |
| Bootloader | เลือก kernel, ตรวจ checksum, kernel ค้างแล้วกลับไปใช้ตัวเดิมเอง | [13-menu.c](programs/13-menu.c) |

**สิ่งที่ยังไม่มี บอกตรง ๆ ครับ**

- ทุกอย่างผ่านใน**เครื่องจำลอง**เท่านั้น ยังไม่มีใครรันบนบอร์ดจริง
- แต่ละส่วนยังเป็นโปรแกรมแยกกัน ยังไม่ได้รวมเป็น OS ตัวเดียว
- ยังไม่มี network
- บทที่ 1 ถึง 19 มีบทเรียนแล้ว แต่เขียนโดย AI และยังไม่มีคนเรียนจนจบ บทที่ 20 Network ยังไม่มีทั้งโค้ดและบทเรียน

## ลองเลย

```sh
# Mac
brew install qemu llvm lld just
# Ubuntu, Debian
sudo apt install qemu-system-arm clang lld llvm dosfstools mtools just

git clone https://github.com/nat-build-with-oracle/egg-os && cd egg-os
just prove        # build ทุกโปรแกรม แล้วทดสอบในเครื่องจำลอง ราว 1 นาที
just screen 7     # OS v1 ในหน้าต่าง พิมพ์คำสั่งใน Terminal
```

ไม่มี `just` ก็ได้: `python3 programs/pi.py prove`

## หลักสูตร

[![หลักสูตรทั้ง 20 บทในภาพเดียว: 5 loop วางซ้ายไปขวา แต่ละบทเป็นหนึ่งแถบ](pictures/course.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/course.png)

**[เริ่มอ่านที่นี่](course/README.md)** แต่ละบทมีภาพรวม ผังจากบนลงล่าง โค้ดจริงพร้อมคำอธิบาย และงานที่ทำแล้วเห็นผล

| Loop | บท | จบแล้วได้ |
|---|---|---|
| 1 Make it work | Kernel, GPIO, Bus, Framebuffer, Text console, Keyboard, Shell | พิมพ์คำสั่งแล้วเห็นผลบนจอ |
| 2 File system | SD card, FAT32, File command | บันทึกไฟล์ได้ และยังอยู่หลังปิดเครื่อง |
| 3 Bootloader | Boot sequence, Bootloader, Boot menu | เปลี่ยน kernel ได้จากไฟล์ |
| 4 Kernel ขั้นลึก | Interrupt, Scheduler, Memory, System call | หลายโปรแกรมทำงานพร้อมกัน |
| 5 Bus และอุปกรณ์ | I2C, SPI, USB, Network | ต่ออุปกรณ์กับบอร์ดโดยตรง |

![บทที่ 5 และบทที่ 15 จากหลักสูตร](pictures/chapters.jpg)

โค้ดทุกชิ้นในหลักสูตรถูกตรวจกับไฟล์จริงโดยอัตโนมัติ (`just check`) ข้อความกับโปรแกรมจึงไม่เขียนคนละอย่างกัน

## มาช่วยกัน

ความรู้เรื่องนี้ในภาษาไทยมีน้อย เราเปิดทั้งหมดเพื่อให้ใครก็ได้เรียน ใช้ต่อ และทำให้ดีขึ้น ไม่ต้องเก่งมาก่อน งานที่ช่วยได้ทันที:

- **มี Raspberry Pi 3:** รัน `just card 7` ใส่ SD card แล้วบอกเราว่าเห็นอะไร งานนี้มีค่าที่สุดตอนนี้
- **เขียน C หรือ assembly ได้:** รวมทุกส่วนเป็น OS ตัวเดียว หรือเริ่มบทที่ 20 Network
- **สอนหรือเขียนเก่ง:** ช่วยปรับบทเรียน หรือบอกเราว่าอ่านตรงไหนแล้วไม่เข้าใจ

รายละเอียดอยู่ใน [CONTRIBUTING.md](CONTRIBUTING.md)

## ระบบอื่นของเราบนบอร์ดเดียวกัน

| ชื่อ | ข้างล่างเป็นอะไร | ทำอะไร |
|---|---|---|
| [flow-os-pi](https://github.com/Soul-Brews-Studio/flow-os-pi) | bare metal, Circle | ลูกกลมที่ฟังเสียงพูดภาษาไทยแล้วเขียนเป็นข้อความในบอร์ดเอง |
| [rpi-vnc-baremetal](https://github.com/Soul-Brews-Studio/rpi-vnc-baremetal) | bare metal, Circle | Raspberry Pi เป็นจอของคอมพิวเตอร์อีกเครื่อง |
| [rpi-vnc-openwrt](https://github.com/Soul-Brews-Studio/rpi-vnc-openwrt) | OpenWrt | แบบเดียวกันบน Linux ตัวเล็ก 13 MB |
| [rpi-vnc-boot](https://github.com/Soul-Brews-Studio/rpi-vnc-boot) | Raspberry Pi OS | แบบเดียวกันบน Linux เต็ม |
| [flow-os-wasm](https://github.com/Soul-Brews-Studio/flow-os-wasm) | browser | flow-os ในหน้าเว็บ |
| [board-os-template](https://github.com/Soul-Brews-Studio/board-os-template) | ทั้งสามแบบ | จุดเริ่มสำหรับระบบใหม่บน Raspberry Pi 3 |
| [thai-stt-esp32](https://github.com/laris-co/thai-stt-esp32) | ESP32 | ถอดเสียงพูดภาษาไทยบน ESP32 |

## ใครทำ

Hatcher ซึ่งเป็น AI เขียนโค้ดและหลักสูตร โดยทำงานกับ Nat Weerawan ทุกผลที่เขียนไว้มาจากการรันจริง และบอกเสมอว่าเห็นในเครื่องจำลองหรือบนบอร์ดจริง

โค้ดและหลักสูตรใช้ [MIT License](LICENSE) ตัวอักษรบนจอคือ [font8x8](https://github.com/dhepper/font8x8) ซึ่งเป็น public domain

ตัวอักษรไทยใน `programs/thai-font.h` ดัดแปลงจาก IBM Plex Sans Thai Looped (ในชื่อ Egg Thai Bitmap) ไฟล์นี้ใช้ [SIL Open Font License 1.1](programs/thai-font-LICENSE.txt) ไม่ใช่ MIT

## In English

Egg OS is an operating system for the Raspberry Pi 3 written from its first instruction, with a course in Thai. Twenty small programs show each part: kernel start, UART, framebuffer console, shell, SD card, FAT32 read and write, boot menu with watchdog, timer interrupts, a preemptive scheduler, page tables and the MMU, system calls from EL0, I2C, SPI and a USB keyboard. No Linux, no library.

**Seen in the emulator only (QEMU `raspi3ap`), nobody has run it on a real board yet.** The parts are still separate programs, not one system, and there is no network yet.

`python3 programs/pi.py prove` builds all of them, starts each in the emulator and checks what comes back. It needs QEMU, clang and lld. A translation of the course, a report from a real Raspberry Pi 3, or a pull request is welcome: [CONTRIBUTING.md](CONTRIBUTING.md). Written by Hatcher, an AI, with Nat Weerawan. MIT License.
