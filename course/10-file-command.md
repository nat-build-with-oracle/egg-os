# บทที่ 10 File command

Loop 2 File system · [← 9 FAT32](09-fat32.md) · [สารบัญ](README.md) · [11 Boot sequence →](11-boot-sequence.md)

[![บทที่ 10 File command ทั้งบทในภาพเดียว](pictures/10-file-command-strip.jpg)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/10-file-command.png)

<sub>กดที่ภาพเพื่อดูภาพใหญ่ แล้วกดซ้ำเพื่อขยาย</sub>

[![บทที่ 10 File command: Overview และผัง](pictures/10-file-command-1-overview.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/10-file-command.png)

[![บทที่ 10 File command: โค้ดจริงของแต่ละหัวข้อ](pictures/10-file-command-2-code.png)](https://github.com/nat-build-with-oracle/egg-os/raw/main/course/pictures/large/10-file-command.png)

## Overview

เพิ่มคำสั่งเกี่ยวกับไฟล์ใน shell

- **10.1 ls**: แสดงชื่อและขนาดไฟล์
- **10.2 cat**: อ่านไฟล์แล้ว print
- **10.3 write**: สร้างไฟล์, จอง cluster, update FAT

## Technical

```
          prompt >
              │
     ┌────────┼────────┐
     ▼        ▼        ▼
    ls       cat     write        10.1 ls
     │        │        │              อ่าน directory, print ชื่อกับขนาด
     │        │        │          10.2 cat
     │        │        │              ตาม cluster chain, print ข้อมูล
     │        │        │          10.3 write
     │        │        │              หา cluster ว่าง, เขียนข้อมูล
     │        │        │              แล้ว update FAT กับ directory
     └────────┼────────┘
              ▼
            FAT32                     บทที่ 9
              │
              ▼
           SD card                    บทที่ 8
              │
              ▼
          power off
              │
              ▼
          power on
              │
              ▼
        cat note.txt                  ข้อความยังอยู่
```

## บทเรียน

เปิดไฟล์เหล่านี้ใน `programs/` ไว้ข้าง ๆ: `fat.h`, `10-files.c`, `shell.h`

### OS v2

shell เดิมจากบทที่ 7 ตารางคำสั่งยาวขึ้น 3 แถว: `ls`, `cat`, `write` ลองในเครื่องจำลอง: `just screen 10` แล้วพิมพ์ `write note.txt hello` ตามด้วย `cat note.txt` หยุดโปรแกรม เปิดใหม่ แล้ว `cat note.txt` อีกครั้ง ข้อความยังอยู่

### ls และ cat

`look` ใน `fat.h` เดินผ่านทุกช่อง entry ใน root directory รวมช่องว่างและไฟล์ที่ลบแล้ว และเรียก function ที่เราส่งให้กับทุกช่อง

```c
if (wanted((struct entry *)(shelf + i), name)) return (struct entry *)(shelf + i);
```

function ตอบ 1 เพื่อหยุด `look` จะคืน entry นั้น ตอบ 0 เพื่อไปต่อ `ls` ส่ง `show` ซึ่งพิมพ์แล้วบอกให้ไปต่อ `find` ส่ง `named` ซึ่งหยุดเมื่อชื่อตรง โค้ดเดินจึงมีที่เดียว

`cat` อ่านทั้งไฟล์ลง buffer 64 KB แล้วเติม 0 ปิดท้ายเพื่อให้ `print` รู้ว่าจบ ไฟล์ตั้งแต่ 64 KB ขึ้นไปถูกปฏิเสธก่อนอ่าน โดยตอบ `no such file` เหมือนไม่มีไฟล์

### write ต้องเรียงลำดับ

การเขียนไฟล์แก้ข้อมูลบนการ์ดหลายที่ และไฟดับได้ทุกเมื่อ `file_write` จึงเรียงลำดับให้ข้อมูลเก่าอยู่ครบจนวินาทีสุดท้าย

1. เขียนข้อความลง cluster ที่ว่าง และต่อ chain ใน FAT ไฟล์เดิมยังไม่ถูกแตะ
2. เขียน directory entry ให้ชี้ไปที่ cluster ใหม่ เป็นการเขียน 1 block ตั้งแต่จุดนี้ข้อความใหม่มีผล
3. คืน cluster ของข้อความเก่า

ไฟดับระหว่างขั้น 1 ได้ไฟล์เดิม ระหว่างขั้น 3 ได้ไฟล์ใหม่ เสียแค่ cluster บางส่วนที่ไม่มีใครใช้ ซึ่งโปรแกรมตรวจดิสก์คืนให้ได้ ถ้าคืน cluster เก่าก่อน ไฟดับตอนนั้นจะเสียทั้งของเก่าและใหม่

FAT มีสองชุด `join` เขียนให้ตรงกันทุกชุด ท้ายสุดเราเขียนว่าไม่รู้จำนวน cluster ว่าง เพื่อให้คอมพิวเตอร์นับใหม่เอง

### ใครเป็นคนตัดสินว่าถูก

kernel เขียนเองและอ่านเองได้ไม่ได้พิสูจน์อะไรมาก ถ้าเข้าใจ FAT32 ผิด ก็ผิดเหมือนกันทั้งสองทาง `just prove 10` จึงให้คอมพิวเตอร์เปิดการ์ดเดียวกัน อ่านไฟล์ และรัน fsck (โปรแกรมตรวจ file system) ผลในเครื่องจำลองต้องเป็น clean

### ลองแก้ดู

ใน `programs/fat.h` ข้ามขั้นที่ 2

```diff
-    sd_write(at, shelf);                            // 2: the entry, at the end. From here on the new text counts
+    // sd_write(at, shelf);                         // 2: the entry, at the end. From here on the new text counts
```

ในเครื่องจำลอง `write note.txt hello` ยังตอบ `written` แต่ `cat note.txt` ตอบ `no such file` ข้อความถูกเขียนลงการ์ดแล้ว แต่ไม่มี entry ชี้ไปหา จึงไม่มีใครหาเจอ ลองกับการ์ดจำลองเท่านั้น

### คำถาม

<details><summary>ทำไมวันที่ของไฟล์เป็น 1 มกราคม 2027 เสมอ?</summary>

Raspberry Pi 3 ไม่มีนาฬิกาที่เดินตอนปิดเครื่อง kernel จึงไม่รู้วันที่ เราใส่ค่าคงที่ OS ทั่วไปถามเวลาจาก network หลังเปิดเครื่อง

</details>

## Code

### 10.1 ls

[programs/10-files.c:9](../programs/10-files.c#L9)

```c
if (!is_file(e)) return 0;
for (int i = 0; i < 11; i++) print_char(e->name[i]);
print(" "); print_number(e->size); print("\n");
…
static void ls(char *_) { look(show, 0); }
```

`look` อ่าน root directory ทีละ entry แล้วเรียก `show` ทุกครั้ง `is_file` ข้าม entry ที่ว่าง ถูกลบ หรือเป็น directory ที่เหลือ print ชื่อกับขนาด

### 10.2 cat

[programs/10-files.c:18](../programs/10-files.c#L18)

```c
struct entry *e = find(name);
…
file_read(e, text);
text[e->size] = 0;
print(text);
```

`find` แปลง note.txt เป็น NOTE TXT แล้วหา entry `file_read` อ่านตาม cluster chain จนครบ `e->size` byte จากนั้น `print` ทั้งไฟล์

### 10.3 write

[programs/fat.h:93](../programs/fat.h#L93)

```c
do if (++c > disk.last) return 0; while (next(c));
join(c, 0x0FFFFFFF);
if (now) join(now, c); else first = c;
…
e->high = first >> 16; e->low = first; e->size = size;
sd_write(at, shelf);
```

`next(c)` เป็น 0 คือ cluster ว่าง `join` จองใน FAT แล้วต่อกับ cluster ก่อนหน้า directory entry เขียนเป็นอย่างสุดท้าย ไฟดับก่อนถึงบรรทัดนั้น ไฟล์เดิมยังอยู่ครบ

## รันดู

```
just prove 10          # build แล้วทดสอบในเครื่องจำลอง
just screen 10      # เปิดจอเป็นหน้าต่าง พิมพ์ใน Terminal
```

## To do

- [ ] บันทึกข้อความ ปิดเครื่อง เปิดใหม่ แล้วอ่านกลับได้
- [ ] เปิดไฟล์เดียวกันบน Mac ได้

---

[← 9 FAT32](09-fat32.md) · [สารบัญ](README.md) · [11 Boot sequence →](11-boot-sequence.md)

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) และ [course/lessons](https://github.com/nat-build-with-oracle/egg-os/tree/main/course/lessons) แก้ที่นั่นครับ</sub>
