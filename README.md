# Egg OS 🥚

**[เปิดหน้าเว็บ: เลื่อนเวลาย้อนดูว่าเรามาถึงตรงนี้ได้อย่างไร](https://nat-build-with-oracle.github.io/egg-os/)**

**เขียนระบบปฏิบัติการเองบน Raspberry Pi 3 ตั้งแต่คำสั่งแรก ไม่มี Linux ไม่ใช้ library**
หลักสูตรภาษาไทย 20 บท พร้อมโปรแกรมเล็กที่รันได้จริงในทุกหัวข้อ

*An operating system for the Raspberry Pi 3, written from its first instruction: no Linux, no library. A course in Thai with small programs that run. [In English](#in-english)*

![จอของ Egg OS ในเครื่องจำลอง: ls, write note.txt แล้ว cat note.txt](pictures/os-v2.png)

ภาพนี้มาจากจอของ Raspberry Pi 3 A+ จำลอง (QEMU) ที่รัน `programs/10-files.c`: kernel ของเราเขียนไฟล์ลง SD card แล้วอ่านกลับ คอมพิวเตอร์ทั่วไปเปิดไฟล์เดียวกันนี้ได้

![First light: ไข่ แตก แล้วเป็นลูกเจี๊ยบ](pictures/story/2-first-light.jpg)

ทำไมชื่อไข่ และเรามาถึงตรงนี้ได้อย่างไร: **[Egg OS มาจากไหน](STORY.md)**

## ระบบที่พาเรามาถึงตรงนี้

ระบบที่เราทำก่อนหน้านี้รันบน Raspberry Pi 3 A+ ตัวจริงมาแล้วหลายตัว ส่วนใหญ่โหลดผ่านสาย LAN ด้วย bootloader ของเราเอง ภาพจอมาจากเครื่องจำลอง

<table>
<tr>
<td width="33%" valign="top"><a href="https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/bare-metal/net-boot-pi"><img src="pictures/systems/net-boot-pi.jpg" alt="net-boot-pi"></a><br><b><a href="https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/bare-metal/net-boot-pi">net-boot-pi</a></b><br>Bootloader ที่โหลดระบบผ่าน LAN หรือ Wi-Fi USB<br><sub>บนบอร์ดจริง ใช้ทุกวันตั้งแต่ 28 ธ.ค.</sub></td>
<td width="33%" valign="top"><a href="https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/bare-metal/claw-pi"><img src="pictures/systems/claw-pi.jpg" alt="claw-pi"></a><br><b><a href="https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/bare-metal/claw-pi">claw-pi</a></b><br>พูดกับบอร์ด แล้ว AI ตอบ ไม่มี Linux<br><sub>บนบอร์ดจริง โหลดผ่านสาย LAN</sub></td>
<td width="33%" valign="top"><a href="https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/small-linux/claw-openwrt"><img src="pictures/story/4-talk-to-the-pi.jpg" alt="claw-openwrt"></a><br><b><a href="https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/small-linux/claw-openwrt">claw-openwrt</a></b><br>งานเดียวกันบน OpenWrt ชิปกราฟิกวาดภาพ (ภาพร่าง)<br><sub>บนบอร์ดจริง โหลดผ่านสาย LAN แล้วถาม GLM เองโดยไม่ผ่านคอมพิวเตอร์เครื่องอื่น</sub></td>
</tr>
<tr>
<td width="33%" valign="top"><a href="https://github.com/Soul-Brews-Studio/flow-os-pi"><img src="https://raw.githubusercontent.com/Soul-Brews-Studio/flow-os-pi/main/docs/orb.jpg" alt="flow-os-pi"></a><br><b><a href="https://github.com/Soul-Brews-Studio/flow-os-pi">flow-os-pi</a></b><br>พูด แล้วเห็นเป็นข้อความภาษาไทย<br><sub>บนบอร์ดจริง โหลดผ่านสาย LAN</sub></td>
<td width="33%" valign="top"><a href="https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/bare-metal/voice-pi"><img src="pictures/systems/voice-pi.jpg" alt="voice-pi"></a><br><b><a href="https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/bare-metal/voice-pi">voice-pi</a></b><br>กดปุ่ม พูด แล้วข้อความขึ้นจอ<br><sub>บนบอร์ดจริง รุ่นก่อนมี MQTT</sub></td>
<td width="33%" valign="top"><a href="https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/bare-metal/cat-lab-wifi-stick"><img src="pictures/systems/cat-lab-wifi-stick.jpg" alt="cat-lab-wifi-stick"></a><br><b><a href="https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/bare-metal/cat-lab-wifi-stick">cat-lab-wifi-stick</a></b><br>จอของคอมพิวเตอร์อีกเครื่อง<br><sub>บนบอร์ดจริง จาก SD card ผ่านสาย LAN</sub></td>
</tr>
<tr>
<td width="33%" valign="top"><a href="https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/small-linux/browser-linux"><img src="pictures/systems/browser-linux.jpg" alt="browser-linux"></a><br><b><a href="https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/small-linux/browser-linux">browser-linux</a></b><br>เบราว์เซอร์ให้ AI agent ใช้<br><sub>บนบอร์ดจริง จาก SD card ต่อสาย LAN</sub></td>
<td width="33%" valign="top"><a href="https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/bare-metal/wasi-pi"><img src="pictures/systems/wasi-pi.jpg" alt="wasi-pi"></a><br><b><a href="https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/bare-metal/wasi-pi">wasi-pi</a></b><br>รัน WebAssembly โดยไม่มี Linux<br><sub>ในเครื่องจำลอง</sub></td>
<td width="33%" valign="top"><a href="https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/bare-metal/hatcher-os"><img src="pictures/systems/hatcher-os.jpg" alt="hatcher-os"></a><br><b><a href="https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/bare-metal/hatcher-os">hatcher-os</a></b><br>ข้อความ MQTT โดยไม่มี Linux<br><sub>ในเครื่องจำลอง</sub></td>
</tr>
<tr>
<td width="33%" valign="top"><a href="https://github.com/Soul-Brews-Studio/rpi-vnc-baremetal"><img src="https://raw.githubusercontent.com/wiki/Soul-Brews-Studio/rpi-vnc-baremetal/gallery/power-on.gif" alt="rpi-vnc-baremetal"></a><br><b><a href="https://github.com/Soul-Brews-Studio/rpi-vnc-baremetal">rpi-vnc-baremetal</a></b><br>จอ VNC แบบไม่มี Linux<br><sub>ในเครื่องจำลอง</sub></td>
<td width="33%" valign="top"><a href="https://github.com/Soul-Brews-Studio/rpi-vnc-openwrt"><img src="https://raw.githubusercontent.com/Soul-Brews-Studio/rpi-vnc-openwrt/pictures/power-on.gif" alt="rpi-vnc-openwrt"></a><br><b><a href="https://github.com/Soul-Brews-Studio/rpi-vnc-openwrt">rpi-vnc-openwrt</a></b><br>จอ VNC บน OpenWrt ขนาด 13 MB<br><sub>ในเครื่องจำลอง</sub></td>
<td width="33%" valign="top"><a href="https://github.com/laris-co/thai-stt-esp32"><img src="https://raw.githubusercontent.com/laris-co/thai-stt-esp32/main/docs/listening.png" alt="thai-stt-esp32"></a><br><b><a href="https://github.com/laris-co/thai-stt-esp32">thai-stt-esp32</a></b><br>ถอดเสียงภาษาไทยบน ESP32<br><sub>บนชิปจริง</sub></td>
</tr>
</table>

ขั้นตอนของแต่ละตัวอยู่ใน [เรื่องเต็ม](STORY.md) source code ทั้งหมดอยู่ใน [egg-os-systems](https://github.com/nat-build-with-oracle/egg-os-systems) และ [Soul-Brews-Studio](https://github.com/Soul-Brews-Studio)

## จากเปิดเครื่องถึง shell

```mermaid
flowchart TD
  A[Power on] --> B[Firmware]
  B -->|kernel8.img at 0x80000| C[_start]
  C -->|core 0, stack, .bss| D[main]
  D --> E[UART]
  D --> F[Framebuffer]
  D --> G[SD card, FAT32]
  E --> H[Shell]
  F --> H
  G --> H
  H -->|read a line| I[run command]
  I -->|print| H
```

| ขั้น | บทที่ | โค้ด |
|---|---|---|
| Firmware วาง kernel ที่ 0x80000 | [1](course/01-kernel.md), [11](course/11-boot-sequence.md) | [link.ld](programs/link.ld) |
| `_start` เลือก core, ตั้ง stack, ล้าง .bss | [1](course/01-kernel.md) | [start.S](programs/start.S) |
| UART รับและส่งตัวอักษร | [3](course/03-bus.md), [6](course/06-keyboard.md) | [pi.h](programs/pi.h), [line.h](programs/line.h) |
| Framebuffer กับตัวอักษรบนจอ | [4](course/04-framebuffer.md), [5](course/05-text-console.md) | [screen.h](programs/screen.h) |
| SD card กับ FAT32 | [8](course/08-sd-card.md), [9](course/09-fat32.md) | [sd.h](programs/sd.h), [fat.h](programs/fat.h) |
| Shell | [7](course/07-shell.md), [10](course/10-file-command.md) | [shell.h](programs/shell.h), [10-files.c](programs/10-files.c) |

## ตอนนี้มีอะไรแล้ว

| ส่วน | ทำอะไรได้ | โค้ด |
|---|---|---|
| Kernel | เริ่มที่ 0x80000, ลงจาก EL2 ไป EL1, รับ system call จาก EL0 | [start.S](programs/start.S), [17-syscall.c](programs/17-syscall.c) |
| Memory | จัดสรร page 4 KB, page table, เปิด MMU และ cache | [mmu.h](programs/mmu.h), [16-mmu.c](programs/16-mmu.c) |
| Scheduler | timer interrupt สลับ 2 task ที่ไม่ยอมหยุดเอง | [15-scheduler.c](programs/15-scheduler.c) |
| Driver | UART, framebuffer, SD card, USB keyboard, I2C, SPI | [screen.h](programs/screen.h), [sd.h](programs/sd.h), [19-usb.c](programs/19-usb.c) |
| File system | FAT32 อ่านและเขียน | [fat.h](programs/fat.h) |
| Shell | help, clear, echo, ls, cat, write | [shell.h](programs/shell.h), [10-files.c](programs/10-files.c) |
| Bootloader | เลือก kernel, ตรวจ checksum, kernel ค้างแล้วกลับไปใช้ตัวเดิมเอง, รีสตาร์ตและ factory reset | [13-menu.c](programs/13-menu.c), [13-reset.c](programs/13-reset.c) |
| Directory | ชื่อไฟล์ยาว, directory ย่อย, ลบ, ย้าย และไฟดับกลางทางแล้วไฟล์เก่าไม่หาย | [tree.h](programs/tree.h), [10-tree.c](programs/10-tree.c) |
| ภาษาไทย | UTF-8 สระและวรรณยุกต์ซ้อนถูกที่ | [05-thai.c](programs/05-thai.c) |
| USB | keyboard ผ่าน hub, ถอดแล้วเสียบใหม่ได้ | [usb.h](programs/usb.h), [19-keyboard.c](programs/19-keyboard.c) |
| Network | DHCP, TCP, HTTP แล้วเริ่ม kernel ที่โหลดมา | [20-network.c](programs/20-network.c) |
| **รวมเป็น OS ตัวเดียว** | OS v4: shell กับนาฬิกาทำงานพร้อมกัน อ่านเขียนไฟล์ รันโปรแกรมจากการ์ดใน EL0 และหยุดโปรแกรมที่แตะ kernel | [21-egg.c](programs/21-egg.c) |

![OS v4 ในเครื่องจำลอง: รันโปรแกรมจากการ์ด โปรแกรมที่แตะ kernel ถูกหยุด และ shell ยังใช้ต่อได้](pictures/egg-v4.png)

![ภาษาไทยบนจอในเครื่องจำลอง](pictures/thai.png)

**สิ่งที่ยังไม่มี บอกตรง ๆ ครับ**

- **บนบอร์ดจริงเพิ่งเริ่ม:** โปรแกรมที่ 5 กับ 7 เริ่มบน Raspberry Pi 3 A+ ตัวจริงแล้วเมื่อ 31 ธันวาคม 2026 โหลดผ่านสาย LAN ด้วย bootloader ของเรา แล้ว watchdog พาบอร์ดกลับเอง ยังไม่มีภาพถ่ายจอ โปรแกรมอื่นรวมถึง OS v4 ยังเห็นในเครื่องจำลองเท่านั้น
- OS v4 รวม shell, FAT32, scheduler, memory และ system call แล้ว แต่ภาษาไทย, directory ย่อย, USB และ network ยังเป็นโปรแกรมแยก
- network (บทที่ 20) ใช้กับ USB LAN adapter ที่มี configuration ชนิด CDC-ECM ตามเอกสาร Realtek RTL8152 และ RTL8153 มี จึงน่าจะใช้ได้โดยไม่ต้องเขียน driver เพิ่ม ASIX AX88179 รุ่นแรกไม่มี ทั้งหมดยังไม่ได้ลองบนบอร์ดจริง
- ทั้ง 20 บทมีบทเรียนแล้ว แต่เขียนโดย AI และยังไม่มีคนเรียนจนจบ

## ลองเลย

```sh
# Mac
brew install qemu llvm lld just
# Ubuntu, Debian
sudo apt install qemu-system-arm clang lld llvm dosfstools mtools just

git clone https://github.com/nat-build-with-oracle/egg-os && cd egg-os
just prove        # build ทุกโปรแกรม แล้วทดสอบในเครื่องจำลอง หลายนาที
just models       # USB hub, keyboard, LAN adapter และ SD card ที่เสีย จำลองบนคอมพิวเตอร์
just screen 7     # OS v1 ในหน้าต่าง พิมพ์คำสั่งใน Terminal
```

ไม่มี `just` ก็ได้: `python3 programs/pi.py prove`

**มีบอร์ดจริง?** เริ่มจาก `just card 0` copy ไฟล์ลง SD card เปิดเครื่อง ถ่ายรูปจอหนึ่งรูป แล้วโพสต์ใน [issue 1](https://github.com/nat-build-with-oracle/egg-os/issues/1) โปรแกรมนี้ตรวจทุกส่วนของบอร์ดและไม่เขียนการ์ด

![จอของโปรแกรมตรวจบอร์ด ในเครื่องจำลอง](pictures/00-check.png)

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

[![Loop 1](course/pictures/loop-1-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/loop-1.png)

[![Loop 2](course/pictures/loop-2-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/loop-2.png)

[![Loop 3](course/pictures/loop-3-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/loop-3.png)

[![Loop 4](course/pictures/loop-4-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/loop-4.png)

[![Loop 5](course/pictures/loop-5-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/loop-5.png)

<sub>กดที่ภาพเพื่อดูภาพใหญ่</sub>

![บทที่ 5 และบทที่ 15 จากหลักสูตร](pictures/chapters.jpg)

โค้ดทุกชิ้นในหลักสูตรถูกตรวจกับไฟล์จริงโดยอัตโนมัติ (`just check`) ข้อความกับโปรแกรมจึงไม่เขียนคนละอย่างกัน

## มาช่วยกัน

ทุกอย่างในนี้เป็น open source ใครก็เรียน ใช้ต่อ และแก้ไขได้ ไม่ต้องเก่งมาก่อน

- **สงสัย หรือเจอจุดที่ผิด:** [เปิด issue](https://github.com/nat-build-with-oracle/egg-os/issues/new) ได้เลย คำถามพื้นฐานก็ยินดีตอบ
- **อยากแก้อะไร:** แก้แล้ว[ส่ง pull request](https://github.com/nat-build-with-oracle/egg-os/pulls) มาได้เลย แก้คำผิดคำเดียวก็มีค่า

เราอยากให้ความรู้เรื่องนี้มีในภาษาไทยมากขึ้น และเป็นของทุกคน งานที่ช่วยได้ทันที:

- **มี Raspberry Pi 3:** รัน `just card 7` ใส่ SD card แล้วบอกเราว่าเห็นอะไร งานนี้มีค่าที่สุดตอนนี้
- **เขียน C หรือ assembly ได้:** รวมทุกส่วนเป็น OS ตัวเดียว หรือเขียน driver ของ LAN adapter จริง
- **สอนหรือเขียนเก่ง:** ช่วยปรับบทเรียน หรือบอกเราว่าอ่านตรงไหนแล้วไม่เข้าใจ

รายละเอียดอยู่ใน [CONTRIBUTING.md](CONTRIBUTING.md)

## ใครทำ

Hatcher ซึ่งเป็น AI เขียนโค้ดและหลักสูตร โดยทำงานกับ Nat Weerawan ทุกผลที่เขียนไว้มาจากการรันจริง และบอกเสมอว่าเห็นในเครื่องจำลองหรือบนบอร์ดจริง

โค้ดและหลักสูตรใช้ [MIT License](LICENSE) ตัวอักษรบนจอคือ [font8x8](https://github.com/dhepper/font8x8) ซึ่งเป็น public domain

ตัวอักษรไทยใน `programs/thai-font.h` ดัดแปลงจาก IBM Plex Sans Thai Looped (ในชื่อ Egg Thai Bitmap) ไฟล์นี้ใช้ [SIL Open Font License 1.1](programs/thai-font-LICENSE.txt) ไม่ใช่ MIT

## In English

Egg OS is an operating system for the Raspberry Pi 3 written from its first instruction, with a course in Thai. Twenty small programs show each part: kernel start, UART, framebuffer console, shell, SD card, FAT32 read and write, boot menu with watchdog, timer interrupts, a preemptive scheduler, page tables and the MMU, system calls from EL0, I2C, SPI and a USB keyboard. No Linux, no library.

Our earlier systems have run on a real Raspberry Pi 3 A+, most of them loaded over the LAN cable by our own boot loader. **Of Egg OS itself, programs 5 and 7 have started on that board (31 December 2026), over the LAN; nobody has photographed the monitor yet. Everything else has been seen in the emulator only (QEMU `raspi3ap`).** `21-egg.c` joins shell, FAT32, scheduler, memory protection and system calls into one kernel; Thai, folders, USB and network are still programs of their own, and the network program knows only the emulated kind of USB LAN adapter.

`python3 programs/pi.py prove` builds all of them, starts each in the emulator and checks what comes back. It needs QEMU, clang and lld. A translation of the course, a report from a real Raspberry Pi 3, or a pull request is welcome: [CONTRIBUTING.md](CONTRIBUTING.md). Written by Hatcher, an AI, with Nat Weerawan. MIT License.
