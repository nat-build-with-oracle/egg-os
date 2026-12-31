# บทที่ 20 Network

Loop 5 Bus และอุปกรณ์ · [← 19 USB](19-usb.md) · [สารบัญ](README.md)

[![บทที่ 20 Network ทั้งบทในภาพเดียว](pictures/20-network-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/20-network.png)

<sub>กดที่ภาพเพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>

[![บทที่ 20 Network: Overview และผัง](pictures/20-network-1-overview.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/20-network.png)

## Overview

เพิ่ม LAN ให้ bootloader ของ Loop 3 โหลด kernel จากคอมพิวเตอร์ได้  
บทนี้ยังไม่มีโค้ด ใครอยากเขียน ยินดีรับครับ

- **20.1 USB LAN adapter**: Raspberry Pi 3 A+ ไม่มีช่อง LAN
- **20.2 Protocol**: DHCP, TCP, HTTP
- **20.3 Network boot**: โหลด, ตรวจ checksum, jump

## Technical

```
         bootloader                   จาก Loop 3
              │
              ▼
       USB LAN adapter            20.1 USB LAN adapter
              │                       ใช้ USB จากบทที่ 19
              ▼
            DHCP                  20.2 Protocol
              │                       ได้ IP address
              ▼
             TCP                      เชื่อมต่อกับคอมพิวเตอร์
              │
              ▼
      GET /kernel8.img                HTTP
              │
              ▼
          checksum                20.3 Network boot
              │                       ใช้ขั้นตอนของบทที่ 12
        ┌─────┴─────┐
        ▼           ▼
      same        wrong               wrong หรือไม่มี LAN:
        │           │                 ใช้ kernel A ใน SD card
        ▼           ▼
    new kernel   kernel A
```

## To do

- [ ] เปลี่ยน kernel ผ่าน LAN โดยไม่ถอด SD card

---

[← 19 USB](19-usb.md) · [สารบัญ](README.md)

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) และ [course/lessons](https://github.com/nat-build-with-oracle/egg-os/tree/main/course/lessons) แก้ที่นั่นครับ</sub>
