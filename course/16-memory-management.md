# บทที่ 16 Memory management

Loop 4 Kernel ขั้นลึก · [← 15 Scheduler](15-scheduler.md) · [สารบัญ](README.md) · [17 System call →](17-system-call.md)

[![บทที่ 16 Memory management ทั้งบทในภาพเดียว](pictures/16-memory-management-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/16-memory-management.png)

<sub>กดที่ภาพเพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>

[![บทที่ 16 Memory management: Overview และผัง](pictures/16-memory-management-1-overview.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/16-memory-management.png)

[![บทที่ 16 Memory management: โค้ดจริงของแต่ละหัวข้อ](pictures/16-memory-management-2-code.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/16-memory-management.png)

## Overview

Page table กำหนดว่า virtual address ไปที่ physical address ใด และใครใช้ได้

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

## บทเรียน

ไฟล์ที่ควรเปิดข้างบทนี้ อยู่ใน `programs/` คือ `16-mmu.c`, `mmu.h`, `vectors.inc`

### ทำไมต้องแปลง address

จนถึงบทนี้ทุกโปรแกรมใช้ address จริงและเขียนได้ทุกที่ task ที่ผิดพลาดเขียนทับ kernel ได้ MMU (memory management unit วงจรใน CPU) อยู่ระหว่าง CPU กับ memory แปลง virtual address ที่โปรแกรมใช้ เป็น physical address จริงตามตารางของเรา address ที่ไม่มีในตารางใช้ไม่ได้ OS ใช้สิ่งนี้แยก memory ของแต่ละ task แต่โปรแกรมของบทนี้มีตารางชุดเดียว ยังไม่แยกตาม task

### Page allocator

memory จึงถูกแจกเป็นก้อนละ 4 KB เรียกว่า page ใช้ทั้งทำตารางของ MMU และเก็บข้อมูล `page_alloc` มี array `used` บอกว่า page ไหนถูกใช้แล้วจาก 512 page หาช่องว่างแรก ล้างเป็น 0 แล้วคืน address `page_free` แค่ทำเครื่องหมายว่าว่าง

ต้องล้างเป็น 0 เพราะ page อาจเคยมีข้อมูลของคนอื่น และตาราง page ที่มีขยะคือตารางที่ชี้ไปมั่ว ๆ

### ตารางสามชั้น

address 39 bit ถูกตัดเป็นส่วน

| bit | ใช้ทำอะไร | หนึ่งช่องครอบคลุม |
|---|---|---|
| 38-30 | ช่องใน L1 | 1 GB |
| 29-21 | ช่องใน L2 | 2 MB |
| 20-12 | ช่องใน L3 | 4 KB |
| 11-0 | ตำแหน่งใน page | ใช้ตรง ๆ |

ตัวอย่าง 0x403010: L1 ช่อง 0, L2 ช่อง 2, L3 ช่อง 3, ตำแหน่ง 0x010

`map_all` ให้ address ใน 2 GB แรกชี้ไปที่ตัวเอง โดย 1 GB แรกใช้ก้อน 2 MB ในสองชั้น และ GB ที่สอง (มี register ของแต่ละ core ที่ 0x40000000) ใช้ช่องเดียวใน L1 kernel จึงทำงานต่อได้หลังเปิด MMU ถ้าคำสั่งที่กำลังรันไม่มีในตาราง คำสั่งถัดไปหลังเปิดจะอ่านไม่ได้ทันที `map` แทนก้อน 2 MB ก้อนหนึ่งด้วยตาราง L3 เมื่ออยากคุมทีละ 4 KB ตาราง L3 ใหม่ว่างทั้งหมด page อื่นใน 2 MB ก้อนนั้นจึงใช้ไม่ได้จนกว่าจะ `map`

### RAM กับอุปกรณ์ไม่เหมือนกัน

เมื่อเปิด cache การอ่าน RAM เร็วขึ้นมาก แต่ register ของอุปกรณ์ห้าม cache: ถ้าอ่าน FR ของ UART จาก cache จะได้ค่าเก่าตลอดไป แต่ละช่องในตารางจึงบอกชนิดด้วย ตั้งแต่ 0x3F000000 ขึ้นไปเราให้เป็น DEVICE

ค่าใน `mmu.h`

| ค่า | ความหมาย |
|---|---|
| `mair_el1` = 0xFF | แบบที่ 0 = 0xFF คือ RAM ปกติ cache แบบ write-back แบบที่ 1 = 0x00 คือ Device-nGnRnE |
| `tcr_el1` bit 0 ถึง 5 = 25 | virtual address กว้าง 64 - 25 = 39 bit |
| `tcr_el1` bit 8 ถึง 13 | ตอน MMU อ่านตาราง ให้ใช้ cache (write-back) และ inner shareable |
| `tcr_el1` bit 14, 15 = 0 | page ขนาด 4 KB |
| `tcr_el1` bit 23 = 1 | ไม่ใช้ตารางชุดที่สอง (`ttbr1_el1`) |
| ช่องในตาราง bit 0, 1 | 1 = ก้อน (block), 3 = ชี้ตารางชั้นถัดไป หรือ page ในชั้น L3 |
| ช่องในตาราง bit 2 ถึง 4 | เลือกแบบใน `mair_el1` |
| ช่องในตาราง bit 8, 9 = 3 | inner shareable ใช้กับ RAM |
| ช่องในตาราง bit 6 | `USER` ให้ EL0 อ่านเขียนได้ |
| ช่องในตาราง bit 10 | AF ต้องเป็น 1 ไม่อย่างนั้นใช้ครั้งแรกจะเกิด fault |
| `sctlr_el1` bit 0, 2, 12 | เปิด MMU, data cache, instruction cache |

### TLB

CPU จำผลการแปลงไว้ใน TLB แก้ตารางแล้วต้องสั่ง `tlbi` ให้ลืมของเก่า ไม่เช่นนั้นการแก้อาจยังไม่มีผล

ARM กำหนดไว้เข้มกว่านั้น: ถ้าเปลี่ยนช่องที่ใช้งานอยู่จาก block เป็นตาราง ต้องทำ break-before-make คือเขียนช่องให้ใช้ไม่ได้ก่อน แล้ว `dsb`, `tlbi`, `dsb` จึงเขียนค่าใหม่ `map` ทำตามลำดับนี้ ในเครื่องจำลองผ่าน บนบอร์ดจริงยังไม่ได้ลอง

### อ่านผล

```
mmu 1 cache 1
page 801000 same
0x403010 is 801010: 12345678
class 25 at 00404000
```

บรรทัดที่ 3: เขียนที่ 0x403010 แล้วค่าไปอยู่ที่ 0x801010 การแปลงทำงาน บรรทัดที่ 4: 0x404000 ไม่มีในตาราง CPU จึงเกิด data abort (class 0x25) และ `fault` บอกได้ว่าเป็น address ไหน

data abort เป็น exception ชนิดหนึ่ง คือ CPU ทำคำสั่งอ่านเขียน memory ไม่ได้ จึงกระโดดเข้า vector table (ช่อง +0x200) แล้วเรียก `fault` 6 bit ของ `esr_el1` ตั้งแต่ bit 26 (`why >> 26`) บอกชนิด เรียกว่า class ส่วน address ที่ผิดอยู่ใน `far_el1`

ผลข้างบนเป็นผลในเครื่องจำลอง โปรแกรมนี้ไม่เปิดจอ ส่วน "จอยังทำงาน" ใน To do เป็นงานต่อยอด

### ลองแก้ดู

ใน `programs/16-mmu.c` map page นั้นก่อนใช้

```diff
+    map(0x404000, page_alloc());
     REG(0x404000) = 1;                              // the next page is not in the map
```

`just run 16` แล้วบรรทัดสุดท้ายเปลี่ยนเป็น `no abort` (ในเครื่องจำลอง) OS จริงใช้เรื่องนี้ให้เป็นประโยชน์: รอให้เกิด abort ก่อน แล้วจึงจอง page และ map ให้ โปรแกรมได้ memory เฉพาะส่วนที่ใช้จริง

ลองเสร็จแล้วเอาบรรทัดที่เพิ่มออก

### คำถาม

<details><summary>สอง task ใช้ address 0x400000 เหมือนกันแต่ข้อมูลคนละชุดได้ไหม?</summary>

ได้ ให้แต่ละ task มีตารางของตัวเอง แล้วเปลี่ยน `ttbr0_el1` ตอนสลับ task พร้อมล้าง TLB address เดียวกันจึงไปคนละ page `21-egg.c` ทำแบบนี้กับโปรแกรมที่รันจากการ์ด

</details>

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

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) และ [course/lessons](https://github.com/nat-build-with-oracle/egg-os/tree/main/course/lessons) แก้ที่นั่นครับ</sub>
