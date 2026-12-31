# บทที่ 16 Memory management

Loop 4 Kernel ขั้นลึก · [← 15 Scheduler](15-scheduler.md) · [สารบัญ](README.md) · [17 System call →](17-system-call.md)

[![บทที่ 16 Memory management ทั้งบทในภาพเดียว](pictures/16-memory-management-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/16-memory-management.png)

<sub>กดที่ภาพเพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>

[![บทที่ 16 Memory management: Overview และผัง](pictures/16-memory-management-1-overview.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/16-memory-management.png)

[![บทที่ 16 Memory management: โค้ดจริงของแต่ละหัวข้อ](pictures/16-memory-management-2-code.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/16-memory-management.png)

## Overview

Page table กำหนดว่าแต่ละ task ใช้ memory ส่วนใดได้

- **16.1 Page allocator**: จัดสรร page ขนาด 4 KB
- **16.2 Page table**: แปลง virtual address เป็น physical address
- **16.3 MMU**: memory attribute ของ RAM และ device, เปิด cache

## Technical

```
     ┌─────────────────┐
     │ page 4 KB  used │          16.1 Page allocator
     │ page 4 KB  free │              alloc: หา page ที่ free
     │ page 4 KB  free │              free: คืน page
     └────────┬────────┘
              ▼
        VA 0x403010               16.2 Page table
              │                       แบ่งเป็น 3 index กับ offset
              ▼
           L1 [0]                     bit 38-30
              │
              ▼
           L2 [2]                     bit 29-21
              │
              ▼
           L3 [3]                     bit 20-12
              │
              ▼
        PA 0x801010                   page 0x801000 + offset 0x010
              │
              ▼
             MMU                  16.3 MMU
              │                       แปลง address ทุกครั้งที่อ่านเขียน
        ┌─────┴─────┐
        ▼           ▼
       RAM        device              RAM: ใช้ cache
                                      device: ไม่ใช้ cache
```

## Code

### 16.1 Page allocator

[programs/mmu.h:34](../programs/mmu.h#L34)

```c
for (u32 i = 0; i < PAGES; i++) {
    if (used[i]) continue;
    used[i] = 1;
    u64 page = POOL + i * 4096;
…
static void page_free(u64 page) {
    used[(page - POOL) / 4096] = 0; }
```

`used` มี 1 ช่องต่อ 1 page หา page แรกที่ว่าง จองไว้ แล้วคำนวณ address จาก `POOL + i * 4096` การคืน page คือเขียน 0 ลงช่องเดิม

### 16.2 Page table

[programs/mmu.h:46](../programs/mmu.h#L46)

```c
u64 *entry = &l2[va >> 21 & 511];
…
u64 *l3 = (u64 *)(*entry & ~4095UL);
l3[va >> 12 & 511] = pa | USED | PAGE | RAM;
```

แต่ละชั้นใช้ 9 bit ของ virtual address เป็น index: `va >> 21 & 511` คือช่องใน L2 `va >> 12 & 511` คือช่องใน L3 ซึ่งเก็บ physical address ในเครื่องจำลอง: เขียนที่ 0x403010 แล้วอ่านได้ที่ 0x801010

### 16.3 MMU

[programs/mmu.h:10](../programs/mmu.h#L10)

```c
l2[i] = i << 21 | USED | VALID | (i < 504 ? RAM : DEVICE);
…
"orr x9, x9, #1\n"
"orr x9, x9, #4\n"
```

block ก่อน 504 (0x3F000000) เป็น `RAM` ใช้ cache ได้ ตั้งแต่นั้นเป็น `DEVICE` ห้ามใช้ cache เพราะค่าเปลี่ยนเอง แล้วเปิด MMU ด้วย bit 0 (`#1`) และ data cache ด้วย bit 2 (`#4`) ของ SCTLR_EL1

## รันดู

```
just prove 16          # build แล้วทดสอบในเครื่องจำลอง
just run 16         # เห็นผลใน Terminal หยุดด้วย Ctrl-A แล้ว X
```

## To do

- [ ] เปิด MMU แล้ว UART และจอยังทำงาน
- [ ] เขียนลง page ที่ไม่ได้ map แล้วได้ data abort

---

[← 15 Scheduler](15-scheduler.md) · [สารบัญ](README.md) · [17 System call →](17-system-call.md)

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) แก้ที่นั่นครับ</sub>
