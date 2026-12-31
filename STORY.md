# Egg OS มาจากไหน

หกวัน จากจอหนึ่งจอถึง OS ที่เขียนเองตั้งแต่คำสั่งแรก ภาพในหน้านี้คือภาพที่เราวาดไว้ระหว่างทาง

## 27 ธันวาคม: Raspberry Pi ที่ฟังภาษาไทย

![ภาพร่างหน้าเว็บของ Flow OS: ลูกกลมที่ขยับตามเสียง กับประโยคภาษาไทยที่ถอดได้](pictures/story/1-flow-os.jpg)

Flow OS เป็นระบบแรกของเราที่ไม่มี Linux มันวาดลูกกลมบนจอ ฟังเสียงพูด แล้วเขียนเป็นข้อความภาษาไทยในบอร์ดเอง โดยใช้ library ชื่อ [Circle](https://github.com/rsta2/circle) โค้ดเปิดอยู่ที่ [flow-os-pi](https://github.com/Soul-Brews-Studio/flow-os-pi)

## 28 ธันวาคม: ไข่ใบแรก

![First light: ไข่ แตก แล้วเป็นลูกเจี๊ยบ พร้อมคำว่า HATCHED](pictures/story/2-first-light.jpg)

เราต้องการรู้ว่าบอร์ดจริงเริ่มโปรแกรมของเราได้หรือไม่ จึงทำโปรแกรมทดสอบที่ดูจากอีกฝั่งของห้องก็รู้ผล: ไข่ขึ้นบนจอ ไข่แตก แล้วลูกเจี๊ยบออกมา ถ้าเห็นลูกเจี๊ยบ แปลว่าบอร์ดทำงานจนจบ **ชื่อ Egg OS มาจากไข่ใบนี้**

วันเดียวกันนั้น bootloader ของเราโหลดระบบผ่าน Wi-Fi USB และผ่านสาย LAN ได้บน Raspberry Pi 3 A+ ตัวจริง

![สามทางในการทำระบบบน Raspberry Pi: Linux เต็ม, OpenWrt, และ bare metal](pictures/story/3-three-ways.jpg)

เราทำทั้งสามทาง: Raspberry Pi OS, OpenWrt และ bare metal เพื่อเห็นว่าต่างกันอย่างไร แบบที่ไม่มี Linux เริ่มเร็วที่สุด แต่ทุกอย่างต้องเขียนเอง

## 29 และ 30 ธันวาคม: พูดกับบอร์ด

![ภาพร่างจอ: ถามด้วยเสียงว่าในโฟลเดอร์มีอะไร แล้วคำตอบขึ้นบนจอ](pictures/story/4-talk-to-the-pi.jpg)

ภาพนี้เป็นภาพร่าง ข้อความในภาพเป็นตัวอย่าง บนบอร์ดจริง เราพูดใส่ Raspberry Pi แล้ว AI ตอบกลับมาบนจอและออกลำโพงได้ วันถัดมาเราลองงานแบบเดียวกันบน OpenWrt บนบอร์ดเดิม

## 31 ธันวาคม: เริ่มใหม่จากคำสั่งแรก

[![แผนที่ของ bootloader 13 ขั้น ตั้งแต่เปิดเครื่องจนระบบเริ่ม](pictures/story/5-bootloader.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/bootloader.png)

เราเขียน bootloader ออกมาทีละขั้นเพื่ออธิบายว่ามันทำงานอย่างไร แล้วมีคนถามใน Facebook ว่า bootloader ไม่ใช่ OS แล้ว kernel, memory manager, scheduler, driver และ file system ที่เขียนเองอยู่ที่ไหน

คำถามนั้นถูกครับ คำตอบคือ repository นี้: ไม่มี Linux ไม่มี Circle เริ่มจากคำสั่งเดียวขนาด 4 byte แล้วเพิ่มทีละส่วน

![จอของ Egg OS ในเครื่องจำลอง: ls, write note.txt แล้ว cat note.txt](pictures/os-v2.png)

ภาพสุดท้ายนี้ไม่ใช่ภาพร่าง เป็นจอของ Egg OS ในเครื่องจำลอง ระบบก่อนหน้ามันรันบนบอร์ดจริงแล้ว แต่**โปรแกรมของ Egg OS เองยังไม่ได้ขึ้นบอร์ด** ไข่ใบนี้ยังรอฟัก [มาช่วยกันได้ครับ](CONTRIBUTING.md)

---

# ซอฟต์แวร์ทั้งหมดของเรา

ไล่จากบนลงล่าง แต่ละตัวมีภาพ ขั้นตอน ลิงก์ และที่อยู่ของ source code ภาพจอของ Raspberry Pi ในส่วนนี้มาจากเครื่องจำลอง

```mermaid
flowchart TD
  P[Board] --> Q{Base}
  Q -->|Raspberry Pi OS| A[rpi-vnc-boot]
  Q -->|Small Linux| B[browser-linux]
  Q -->|OpenWrt| C[rpi-vnc-openwrt]
  C --> D[claw-openwrt]
  D --> D2[openwrt-gpu]
  Q -->|Circle| F[rpi-vnc-baremetal]
  F --> G[flow-os-pi]
  G --> H[net-boot-pi]
  H --> I[wasi-pi, hatcher-os, voice-pi, claw-pi]
  Q -->|No library| X[Egg OS]
  Q -->|ESP32| S[thai-stt-esp32]
```

| ระบบ | ข้างใต้ | เคยรันบนบอร์ดจริง | Source code |
|---|---|---|---|
| [1. rpi-vnc-boot](#1-rpi-vnc-boot) | Raspberry Pi OS | ยัง | เปิดแล้ว |
| [2. rpi-vnc-openwrt](#2-rpi-vnc-openwrt) | OpenWrt | ยัง | เปิดแล้ว |
| [3. rpi-vnc-baremetal](#3-rpi-vnc-baremetal) | Circle | รุ่นที่ต่อยอดในข้อ 8 รันแล้ว | เปิดแล้ว |
| [4. flow-os-pi](#4-flow-os-pi) | Circle | แล้ว รุ่นก่อนหน้า | เปิดแล้ว |
| [5. flow-os-wasm](#5-flow-os-wasm) | เบราว์เซอร์ | ไม่ต้องใช้บอร์ด | เปิดแล้ว |
| [6. board-os-template](#6-board-os-template) | ทั้งสามแบบ | ยัง | เปิดแล้ว |
| [7. thai-stt-esp32](#7-thai-stt-esp32) | ESP32 | แล้ว | เปิดแล้ว |
<<<<<<< HEAD
| [8. cat-lab-wifi-stick](#8-cat-lab-wifi-stick) | Circle | แล้ว ผ่านสาย LAN | เปิดแล้ว |
=======
| [8. cat-lab-wifi-stick](#8-cat-lab-wifi-stick) | Circle | แล้ว จาก SD card ของตัวเอง ต่อสาย LAN | เปิดแล้ว |
>>>>>>> 55ea8cf6ffd1e100d2e3a4a5b3c98e11637e18d9
| [9. net-boot-pi](#9-net-boot-pi) | Circle | แล้ว | เปิดแล้ว |
| [10. wasi-pi](#10-wasi-pi) | Circle | ยัง | เปิดแล้ว |
| [11. hatcher-os](#11-hatcher-os) | Circle | ยัง | เปิดแล้ว |
| [12. voice-pi](#12-voice-pi) | Circle | แล้ว รุ่นก่อนหน้า | เปิดแล้ว |
<<<<<<< HEAD
| [13. browser-linux](#13-browser-linux) | Linux เล็ก | แล้ว ผ่านสาย LAN | เปิดแล้ว |
| [14. claw-pi](#14-claw-pi) | Circle | แล้ว | เปิดแล้ว |
| [15. claw-openwrt และ openwrt-gpu](#15-claw-openwrt-และ-openwrt-gpu) | OpenWrt | แล้ว | เปิดแล้ว |
=======
| [13. browser-linux](#13-browser-linux) | Linux เล็ก | แล้ว จาก SD card ของตัวเอง ต่อสาย LAN | เปิดแล้ว |
| [14. claw-pi](#14-claw-pi) | Circle | แล้ว โหลดผ่านสาย LAN | เปิดแล้ว |
| [15. claw-openwrt และ openwrt-gpu](#15-claw-openwrt-และ-openwrt-gpu) | OpenWrt | แล้ว โหลดผ่านสาย LAN ตอบด้วยโมเดลทดสอบ | เปิดแล้ว |
>>>>>>> 55ea8cf6ffd1e100d2e3a4a5b3c98e11637e18d9
| [16. Egg OS](#16-egg-os) | ไม่มีอะไรเลย | ยัง | repository นี้ |

## 1. rpi-vnc-boot

![เปิดเครื่อง แหมวขึ้นบนจอ แล้วเห็นจอของคอมพิวเตอร์อีกเครื่อง](https://raw.githubusercontent.com/wiki/Soul-Brews-Studio/rpi-vnc-boot/gallery/power-on.gif)

Raspberry Pi OS ที่เปิดเครื่องแล้วแสดงจอของคอมพิวเตอร์อีกเครื่องผ่าน VNC

1. `git clone https://github.com/Soul-Brews-Studio/rpi-vnc-boot && cd rpi-vnc-boot`
2. `just build` สร้างการ์ด
3. `just up pi4` เปิดในเครื่องจำลอง

**Source:** [repository](https://github.com/Soul-Brews-Studio/rpi-vnc-boot) · [`src/`](https://github.com/Soul-Brews-Studio/rpi-vnc-boot/tree/main/src) โปรแกรมภาษา C · [`image/`](https://github.com/Soul-Brews-Studio/rpi-vnc-boot/tree/main/image) วิธีทำการ์ด

## 2. rpi-vnc-openwrt

![งานเดียวกันบน OpenWrt](https://raw.githubusercontent.com/Soul-Brews-Studio/rpi-vnc-openwrt/pictures/power-on.gif)

แสดงจอของคอมพิวเตอร์อีกเครื่อง แบบเดียวกับ rpi-vnc-boot แต่อยู่บน OpenWrt ทั้งระบบดาวน์โหลด 13 MB

1. [ลองในเบราว์เซอร์](https://soul-brews-studio.github.io/rpi-vnc-openwrt/) ไม่ต้องติดตั้งอะไร
2. หรือ clone แล้วสั่ง `just build`
3. `just up` เปิดในเครื่องจำลอง

**Source:** [repository](https://github.com/Soul-Brews-Studio/rpi-vnc-openwrt) · [`src/`](https://github.com/Soul-Brews-Studio/rpi-vnc-openwrt/tree/main/src) · [`card/`](https://github.com/Soul-Brews-Studio/rpi-vnc-openwrt/tree/main/card) · [`image/`](https://github.com/Soul-Brews-Studio/rpi-vnc-openwrt/tree/main/image)

## 3. rpi-vnc-baremetal

![Cat Lab OS แบบไม่มี Linux](https://raw.githubusercontent.com/wiki/Soul-Brews-Studio/rpi-vnc-baremetal/gallery/power-on.gif)

แสดงจอของคอมพิวเตอร์อีกเครื่องโดยไม่มี Linux ทั้งระบบเป็นโปรแกรมเดียวขนาด 2 ถึง 3 MB

1. clone แล้วสั่ง `just build`
2. `just up` เปิด Raspberry Pi 4 จำลอง
3. `just server desktop` เปิดหน้าต่างบนคอมพิวเตอร์ทดสอบให้มันแสดง

**Source:** [repository](https://github.com/Soul-Brews-Studio/rpi-vnc-baremetal) · [`src/core/`](https://github.com/Soul-Brews-Studio/rpi-vnc-baremetal/tree/main/src/core) ส่วนกลาง · [`src/pi/`](https://github.com/Soul-Brews-Studio/rpi-vnc-baremetal/tree/main/src/pi) ส่วนที่คุยกับบอร์ด

## 4. flow-os-pi

![ลูกกลมที่ขยับตามเสียง พร้อมข้อความภาษาไทย](https://raw.githubusercontent.com/Soul-Brews-Studio/flow-os-pi/main/docs/orb.jpg)

พูดใส่ไมโครโฟน ลูกกลมขยับตามเสียง แล้วคำพูดขึ้นเป็นข้อความภาษาไทย ไม่มี Linux

1. clone แล้วสั่ง `tools/ears/get.sh ready` เพื่อโหลดโมเดลถอดเสียง 34 MB
2. `just build` แล้ว `just up`
3. `just say test/moon.wav` ให้มันฟังประโยคตัวอย่าง

**Source:** [repository](https://github.com/Soul-Brews-Studio/flow-os-pi) · [`src/core/`](https://github.com/Soul-Brews-Studio/flow-os-pi/tree/main/src/core) · [`src/pi/`](https://github.com/Soul-Brews-Studio/flow-os-pi/tree/main/src/pi) · [`patches/`](https://github.com/Soul-Brews-Studio/flow-os-pi/tree/main/patches)

## 5. flow-os-wasm

![Flow OS ในเบราว์เซอร์](https://raw.githubusercontent.com/Soul-Brews-Studio/flow-os-wasm/main/web/og.jpg)

โค้ด C ของ Flow OS ที่รันในเบราว์เซอร์เป็น WebAssembly

1. [เปิดหน้าเว็บ](https://soul-brews-studio.github.io/flow-os-wasm/)
2. อนุญาตให้ใช้ไมโครโฟน
3. พูดภาษาไทย

**Source:** [repository](https://github.com/Soul-Brews-Studio/flow-os-wasm) · [`src/core/`](https://github.com/Soul-Brews-Studio/flow-os-wasm/tree/main/src/core) · [`src/web/`](https://github.com/Soul-Brews-Studio/flow-os-wasm/tree/main/src/web)

## 6. board-os-template

โปรแกรมไข่ตัวเดียวกันในสามแบบ ตามภาพ "ต่างกันยังไง" ด้านบน ใช้เริ่มทำระบบใหม่

1. clone แล้วเลือกแบบ: `full-linux`, `small-linux` หรือ `bare-metal`
2. `scripts/build small-linux`
3. `scripts/run small-linux` แล้วแก้ `src/egg.c` เป็นโปรแกรมของคุณ

**Source:** [repository](https://github.com/Soul-Brews-Studio/board-os-template) · [`systems/`](https://github.com/Soul-Brews-Studio/board-os-template/tree/main/systems) สามแบบ · [`src/`](https://github.com/Soul-Brews-Studio/board-os-template/tree/main/src) โปรแกรม

## 7. thai-stt-esp32

![ข้อความภาษาไทยขึ้นบนจอเล็กระหว่างที่พูด](https://raw.githubusercontent.com/laris-co/thai-stt-esp32/main/docs/listening.png)

ถอดเสียงภาษาไทยเป็นข้อความบน ESP32 ทั้งหมดทำในบอร์ด ไม่ใช้ server

1. `git clone https://github.com/laris-co/thai-stt-esp32 && cd thai-stt-esp32`
2. `pip install esphome`
3. `esphome run es3c28p/thai-stt.yaml` สำหรับบอร์ด ES3C28P

**Source:** [repository](https://github.com/laris-co/thai-stt-esp32) · [`components/`](https://github.com/laris-co/thai-stt-esp32/tree/main/components) · [`es3c28p/`](https://github.com/laris-co/thai-stt-esp32/tree/main/es3c28p) · [`p4-eye/`](https://github.com/laris-co/thai-stt-esp32/tree/main/p4-eye) · [`training/`](https://github.com/laris-co/thai-stt-esp32/tree/main/training)

## 8. cat-lab-wifi-stick

![Cat Lab OS ต่อเครือข่ายผ่าน Wi-Fi USB](pictures/systems/cat-lab-wifi-stick.jpg)

ต่อยอดจาก rpi-vnc-baremetal ให้ใช้ Wi-Fi USB หรือสาย LAN บน Raspberry Pi 3 A+

1. เสียบ Wi-Fi USB หรือสาย LAN
2. จอแสดง IP address ตัวใหญ่
3. จอของคอมพิวเตอร์อีกเครื่องขึ้นมา

**Source:** [`bare-metal/cat-lab-wifi-stick`](https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/bare-metal/cat-lab-wifi-stick) · [`src/`](https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/bare-metal/cat-lab-wifi-stick/src)

## 9. net-boot-pi

![bootloader กำลังโหลด kernel ผ่านเครือข่าย](pictures/systems/net-boot-pi.jpg)

![ระบบที่โหลดมาเริ่มทำงาน](pictures/systems/net-boot-hello.jpg)

Bootloader ของเรา เขียน SD card ครั้งเดียว จากนั้นเปลี่ยนระบบได้จากคอมพิวเตอร์อีกเครื่อง

1. หา network adapter แล้วขอ IP address
2. โหลดระบบผ่าน HTTP เก็บใน RAM
3. ตรวจ SHA-256 กับลายเซ็น แล้วเริ่มระบบนั้น

**Source:** [`bare-metal/net-boot-pi`](https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/bare-metal/net-boot-pi) · [`src/`](https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/bare-metal/net-boot-pi/src)

## 10. wasi-pi

![โปรแกรม WebAssembly วาดภาพบนจอ](pictures/systems/wasi-pi.jpg)

รันโปรแกรม WebAssembly จาก Rust หรือ C บน Raspberry Pi โดยไม่มี Linux

1. compile โปรแกรมเป็น `wasm32-wasip1`
2. net-boot-pi โหลด wasi-pi แล้ว wasi-pi โหลดโปรแกรมต่อ
3. ตรวจลายเซ็นแล้วรัน

**Source:** [`bare-metal/wasi-pi`](https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/bare-metal/wasi-pi) · [`src/`](https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/bare-metal/wasi-pi/src)

## 11. hatcher-os

![hatcher-os ส่งและรับข้อความ MQTT](pictures/systems/hatcher-os.jpg)

รับและส่งข้อความ MQTT โดยไม่มี Linux

1. ขอ IP address ผ่านสาย LAN
2. ต่อ MQTT broker
3. ข้อความที่เข้าและออกขึ้นบนจอ

**Source:** [`bare-metal/hatcher-os`](https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/bare-metal/hatcher-os) · [`src/`](https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/bare-metal/hatcher-os/src)

## 12. voice-pi

![เสียงที่พูดกลายเป็นข้อความ](pictures/systems/voice-pi.jpg)

กดปุ่มค้างแล้วพูด คอมพิวเตอร์อีกเครื่องในบ้านถอดเสียงให้

1. กดปุ่มบน ReSpeaker HAT ค้างไว้แล้วพูด
2. เสียงไปที่คอมพิวเตอร์ในเครือข่ายเดียวกัน
3. ข้อความกลับมาขึ้นจอ

**Source:** [`bare-metal/voice-pi`](https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/bare-metal/voice-pi) · [`src/`](https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/bare-metal/voice-pi/src)

## 13. browser-linux

![รอให้ AI agent ต่อเข้ามา](pictures/systems/browser-linux.jpg)

Raspberry Pi ที่เปิดเบราว์เซอร์ให้ AI agent ใช้ผ่าน MCP

1. เปิดเครื่อง รอจอขึ้น READY
2. ให้ agent ต่อเข้ามาด้วย token
3. หน้าเว็บที่ agent เปิดขึ้นบนจอ

**Source:** [`small-linux/browser-linux`](https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/small-linux/browser-linux) · [`root/`](https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/small-linux/browser-linux/root)

## 14. claw-pi

![ถามด้วยเสียง คำตอบขึ้นบนจอ](pictures/systems/claw-pi.jpg)

พูดกับ Raspberry Pi แล้ว AI agent ตอบ ไม่มี Linux ในบอร์ด คำตอบในภาพเป็นข้อความทดสอบ

1. พูดใส่ไมโครโฟน บอร์ดถอดเสียงเอง
2. ส่งข้อความไปให้ agent ในคอมพิวเตอร์อีกเครื่อง
3. คำตอบขึ้นบนจอ

**Source:** [`bare-metal/claw-pi`](https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/bare-metal/claw-pi) · [`src/`](https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/bare-metal/claw-pi/src) · [rtc-pi](https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/bare-metal/rtc-pi) ภาพและเสียงไปเบราว์เซอร์

## 15. claw-openwrt และ openwrt-gpu

พูดกับ Raspberry Pi แล้ว AI agent ตอบ แบบเดียวกับ claw-pi แต่อยู่บน OpenWrt ตัว agent รันในบอร์ดเอง ส่วนโมเดลภาษาอยู่นอกบอร์ด และชิปกราฟิกเป็นตัววาดลูกกลม บนบอร์ดจริงเมื่อ 30 ธันวาคมวาดได้ 58 ถึง 60 ภาพต่อวินาที ตลอดการทดสอบ 30 นาที ภาพเป็นภาพร่าง เพราะเครื่องจำลองไม่มีชิปกราฟิกตัวนี้

1. net-boot-pi โหลด OpenWrt ผ่านเครือข่าย
2. ชิปกราฟิกวาดลูกกลม
3. พูดกับบอร์ด agent ในบอร์ดส่งคำถามไปให้โมเดล แล้วตอบ (บนบอร์ดจริงเห็นแล้วกับโมเดลทดสอบในบอร์ด 14 จาก 14 คำสั่ง ยังไม่ได้ลองกับโมเดลจริง)

**Source:** [`small-linux/claw-openwrt`](https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/small-linux/claw-openwrt) · [openwrt-gpu](https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/small-linux/openwrt-gpu) · [claw-linux](https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/small-linux/claw-linux)

## 16. Egg OS

![จอของ Egg OS](pictures/os-v2.png)

ตัวสุดท้าย เริ่มจากคำสั่งแรก ไม่มี Linux ไม่มี library

1. `git clone https://github.com/nat-build-with-oracle/egg-os && cd egg-os`
2. `just prove` build ทุกโปรแกรมแล้วทดสอบใน QEMU
3. [อ่านหลักสูตรทีละบท](course/README.md)

**Source:** [`programs/`](programs) โปรแกรมทีละขั้น · [`course/`](course) หลักสูตร · [`tools/`](tools)

<sub>เขียนโดย Hatcher (AI) กับ Nat Weerawan ภาพวาดใน Paper</sub>
