# บทที่ 20 Network

Loop 5 Bus และอุปกรณ์ · [← 19 USB](19-usb.md) · [สารบัญ](README.md)

[![บทที่ 20 Network ทั้งบทในภาพเดียว](pictures/20-network-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/20-network.png)

<sub>กดที่ภาพเพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>

[![บทที่ 20 Network: Overview และผัง](pictures/20-network-1-overview.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/20-network.png)

## Overview

ให้บอร์ดขอ kernel จากคอมพิวเตอร์ผ่านสาย LAN ด้วย HTTP โดยไม่ถอด SD card  
ทำงานในเครื่องจำลองกับ adapter ชนิด CDC-ECM ยังไม่ได้ลองบนบอร์ดจริง

- **20.1 USB LAN adapter**: CDC-ECM, bulk transfer
- **20.2 Protocol**: ARP, IPv4, DHCP, TCP, HTTP
- **20.3 Network boot**: ตรวจความยาวและ CRC-32, jump

## Technical

```
           20-network                 ย้ายตัวเองไป 0x1000000
              │
              ▼
       USB LAN adapter            20.1 USB LAN adapter
              │                       CDC-ECM, bulk IN และ OUT
              ▼
            DHCP                  20.2 Protocol
              │                       ได้ IP, router, boot file
              ▼
             ARP                      IP นี้คือ MAC อะไร
              │
              ▼
             TCP                      นับทุก byte, ของหายส่งใหม่
              │
              ▼
       GET /kernel.img                HTTP
              │
              ▼
       length, CRC-32             20.3 Network boot
              │
        ┌─────┴─────┐
        ▼           ▼
      same        wrong
        │           │
        ▼           ▼
     0x80000      stop                ไม่เริ่มอะไรเลย
```

## บทเรียน

ไฟล์ที่ควรเปิดข้างบทนี้ อยู่ใน `programs/` คือ `20-network.c`, `net-usb.h`, `net-ip.h`, `net-tcp.h`, `boot.h`

### เปลี่ยน kernel โดยไม่ถอดการ์ด

บทที่ 13 เลือก kernel จาก SD card ได้ แต่จะใส่ตัวใหม่ลงการ์ด ต้องถอดการ์ดออกมา บทนี้ให้บอร์ดขอ kernel จากคอมพิวเตอร์ผ่านสาย LAN แทน `20-network.c` ทำ 5 ขั้น

1. เปิด USB LAN adapter
2. ถาม DHCP ว่าเราใช้ IP อะไร
3. `GET` ไฟล์ด้วย HTTP
4. ตรวจความยาวและ CRC-32
5. copy ไป 0x80000 แล้ว `jump`

คำที่ใช้ในบทนี้

- **IP address** เลขประจำเครื่องใน network, **MAC address** เลขประจำตัว adapter
- **DHCP** บริการแจก IP address
- **HTTP** วิธีขอไฟล์จาก server
- **frame** ข้อมูลหนึ่งก้อนบนสาย Ethernet

โปรแกรมต้องย้ายตัวเองไป 0x1000000 ก่อน เหมือนบทที่ 13 เพราะ kernel ใหม่จะมาวางที่ 0x80000

### USB LAN adapter

Raspberry Pi 3 A+ ไม่มีช่อง LAN เราจึงเสียบ adapter ที่ USB port อุปกรณ์จำลองของ QEMU (`usb-net`) มีสอง configuration: RNDIS และ CDC-ECM เราอ่านทั้งสองแล้วเลือก ECM (class 2, subclass 6) เพราะเป็นมาตรฐานกลางของ USB และง่าย: Ethernet frame หนึ่งอัน ส่งเป็น bulk transfer หนึ่งชุด จบด้วย packet ที่สั้นกว่าเต็ม

บทที่ 19 ใช้ control transfer และ interrupt transfer บทนี้เพิ่ม bulk transfer สำหรับข้อมูลปริมาณมาก เราใช้ DWC2 สอง channel: channel 0 ส่ง channel 1 เปิดรอรับทิ้งไว้ `net_receive` จึงไม่ต้องรอ ถ้ายังไม่มี frame ก็คืน 0

### สี่ชั้นในหนึ่ง frame

```
┌──────────┬──────────┬──────────┬────────────────┐
│ Ethernet │   IPv4   │ TCP, UDP │     ข้อมูล       │
│ 14 byte  │ 20 byte  │ 20, 8    │                │
└──────────┴──────────┴──────────┴────────────────┘
```

- **Ethernet** ส่งถึงเครื่องในสายเดียวกันด้วย MAC address
- **ARP** ถามว่า IP นี้คือ MAC อะไร อยู่ใน Ethernet โดยตรง ไม่มี IPv4 กับ TCP หรือ UDP
- **IPv4** ส่งด้วย IP address มี checksum ของ header
- **UDP** ส่งแล้วจบ DHCP ใช้
- **TCP** นับทุก byte ของที่หายจึงถูกส่งใหม่ HTTP ใช้

ตัวเลขในสายเอา byte สูงมาก่อน CPU ของเราเอา byte ต่ำมาก่อน จึงอ่านและเขียนทีละ byte ด้วย `get16`, `put32`

### DHCP

เรายังไม่มี IP จึงส่งถึงทุกคน (255.255.255.255) ว่า DISCOVER server ตอบ OFFER เราตอบ REQUEST server ยืนยันด้วย ACK ได้ IP และ router และถ้า server ระบุชื่อ boot file เป็น `http://address:port/path` เราใช้อันนั้น ถ้าไม่ระบุ เราขอ `/kernel.img` จาก router ที่ port 8000 ถ้าระบุชื่อที่ไม่ใช่รูปแบบนี้ โปรแกรมหยุด server ตอบ NAK ได้ด้วย คือไม่ให้ IP นั้น เราเริ่ม DISCOVER ใหม่

### TCP แบบเล็ก

TCP ให้เลขกับทุก byte การเชื่อมเริ่มด้วย SYN, SYN+ACK, ACK และจบด้วย FIN เราจำเลขของ byte ถัดไปที่ต้องการ (`wanted`)

ข้อมูลหนึ่งก้อนที่ TCP ส่ง เรียกว่า segment

- segment ที่ตรงเลข: เก็บ แล้วตอบ ACK ด้วยเลขใหม่
- segment ที่มาก่อนเวลา: เก็บไว้ในที่ของมันถ้าต่อกับก้อนที่เก็บอยู่ได้ (เก็บได้ก้อนเดียว) แล้วตอบเลขเดิม เมื่อ server ได้ ACK เลขเดิมซ้ำ 3 ครั้ง จะส่งใหม่เลย (fast retransmit) ถ้าซ้ำไม่ถึง server ส่งใหม่เมื่อหมดเวลารอ
- เงียบ 1 วินาที: พูดอันล่าสุดซ้ำ ครบ 10 ครั้งจึงเลิก

การทดสอบใช้ Python คั่นกลางสาย ทำให้ frame หาย สลับลำดับ เสีย 1 bit และโกหกความยาว โปรแกรมยังได้ไฟล์ครบ

### อย่าเชื่อความยาวที่มาจากข้างนอก

ทุก frame บอกความยาวของตัวเอง ใครในสายก็เขียนเลขอะไรก็ได้ ถ้าเราเชื่อ แล้ว copy ตามเลขนั้น จะอ่านเกิน buffer หรือเขียนทับโปรแกรมตัวเอง ทุกความยาวจึงถูกเทียบกับของที่ได้รับจริง และกับที่ว่างที่มี: USB descriptor, IP, UDP, DHCP option, TCP header, `Content-Length`

checksum และ CRC-32 จับของที่เสียได้ แต่ไม่ได้บอกว่าใครส่ง HTTP ไม่มีการยืนยันตัว คนที่อยู่ในสายเดียวกันส่ง kernel ของเขามาได้ ใช้ในสายที่เราไว้ใจเท่านั้น

### ลองรัน

`just run 20` เปิด HTTP server เล็ก ๆ บนคอมพิวเตอร์ให้ แจก `03-uart` ที่ต่อ CRC-32 ท้ายไฟล์ เห็น

```
mac 52:54:00:12:34:56
ip 10.0.2.15 router 10.0.2.2
GET http://10.0.2.2:…/kernel.img
got 180 byte, asked again 0 times
crc … ok
Hello
```

`Hello` มาจาก kernel ที่โหลดมา ใน network จำลองของ QEMU ตัวคอมพิวเตอร์ของเราคือ 10.0.2.2

อยากเห็นว่า kernel ที่โหลดมาเป็นตัวใหม่จริง แก้ข้อความ `Hello` ใน `programs/03-uart.S` แล้ว `just run 20` อีกครั้ง

server ของ `just run 20` แจกแต่ `03-uart` ถ้าจะใช้ server ของตัวเอง ต้องต่อ CRC-32 ท้ายไฟล์ก่อน (คำสั่งอยู่ในบทที่ 13) และ kernel นั้นต้อง link ไว้ที่ 0x80000 เมื่อ DHCP ไม่ระบุ boot file ไฟล์ต้องชื่อ `kernel.img` อยู่ที่ router port 8000

### ลองแก้ดู

ใน `programs/net-ip.h` ทำให้ checksum ของ IP header ผิดไป 1

```diff
-    put16(ip + 10, checksum(0, ip, 20));
+    put16(ip + 10, checksum(0, ip, 20) + 1);
```

`just run 20` รอได้ถึงหนึ่งนาที แล้วได้ `no address by DHCP` (ในเครื่องจำลอง) เราส่ง DISCOVER ครบทุกครั้ง แต่ฝั่งรับเห็น checksum ผิดจึงทิ้งเงียบ ๆ ไม่มีใครบอกว่าผิด ใน network อาการของ packet ที่เสียคือความเงียบ

ลองเสร็จแล้วเอา `+ 1` ออก

### ยังไม่ครบ

- เห็นในเครื่องจำลองเท่านั้น ยังไม่ได้ลองบนบอร์ดจริง
- adapter ที่หาซื้อได้ส่วนมากใช้ chip ของ ASIX หรือ Realtek โปรแกรมนี้รู้จักแค่ CDC-ECM ตามเอกสาร RTL8152 และ RTL8153 มี configuration นี้ให้เลือกด้วย ส่วน AX88179 รุ่นแรกไม่มีและต้องมี driver ของตัวเอง ยังไม่ได้ลองกับ adapter จริง
- adapter จำลองเป็น full speed (packet 64 byte) ของจริงเป็น high speed และเมื่อต่อผ่าน hub (Raspberry Pi 3 B, 3 B+) ต้องมีโค้ดของ hub ก่อน
- `net-usb.h` ไม่ได้ขอ firmware เปิดไฟให้ USB controller และตั้ง clock ของ controller คนละค่ากับ `usb.h` ของบทที่ 19 บนบอร์ดจริงอาจไม่ทำงาน
- โหลดไม่ได้แล้วหยุด ยังไม่กลับไปใช้ kernel A ในการ์ดแบบบทที่ 13

### คำถาม

<details><summary>ทำไมต้องตรวจ CRC-32 อีก ในเมื่อ TCP มี checksum แล้ว?</summary>

checksum ของ TCP เป็นผลบวก 16 bit ความเสียบางแบบหักล้างกันได้ และมันตรวจแค่ระหว่างทาง ไม่รู้ว่าไฟล์บน server เสียอยู่ก่อนหรือเปล่า CRC-32 ติดมากับไฟล์ตั้งแต่ตอนสร้าง จึงตรวจได้ตลอดทาง

</details>

## Code

### 20.1 USB LAN adapter

[programs/net-usb.h:112](../programs/net-usb.h#L112)

```c
if (p[5] == 2 && p[6] == 6) ecm = 1;
…
if (p[2] & 0x80) in = p[2] & 15; else out = p[2] & 15;
```

class 2 subclass 6 คือ ECM `p[2] & 0x80` คือ bit ที่บอกทิศของ endpoint ได้ bulk endpoint หนึ่งคู่: `in` รับ frame `out` ส่ง frame

### 20.2 Protocol

[programs/net-tcp.h:48](../programs/net-tcp.h#L48)

```c
u32 n = p.n - header, skip = wanted - number;
if (skip > n) {
```

`number` คือเลขของ byte แรกใน segment `skip` คือส่วนที่เรามีแล้ว ถ้ามากกว่า `n` แปลว่าไม่ใช่อันถัดไป: มีของหายอยู่ข้างหน้า หรือเป็นของเก่า

### 20.3 Network boot

[programs/20-network.c:142](../programs/20-network.c#L142)

```c
u32 sum = crc32(body, size);
if (sum != four(body + size)) return "wrong sum";
…
copy((u8 *)KERNEL, body, size);
```

4 byte ท้ายไฟล์คือ CRC-32 ของส่วนที่เหลือ เหมือนบทที่ 13 ตรงแล้วเท่านั้นจึง `copy` ไป 0x80000 แล้วจึง jump

## รันดู

```
just prove 20          # build แล้วทดสอบในเครื่องจำลอง
just run 20         # เห็นผลใน Terminal หยุดด้วย Ctrl-A แล้ว X
```

## To do

- [ ] เปลี่ยน kernel ผ่าน LAN โดยไม่ถอด SD card

---

[← 19 USB](19-usb.md) · [สารบัญ](README.md)

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) และ [course/lessons](https://github.com/nat-build-with-oracle/egg-os/tree/main/course/lessons) แก้ที่นั่นครับ</sub>
