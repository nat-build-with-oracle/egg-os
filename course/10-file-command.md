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

[programs/fat.h:76](../programs/fat.h#L76)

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

<sub>หน้านี้สร้างจาก [COURSE.md](../COURSE.md) แก้ที่นั่นครับ</sub>
