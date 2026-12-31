# ลองบนบอร์ดจริงครั้งแรก

**โปรแกรมที่ 5 กับ 7 เริ่มบน Pi 3 A+ ตัวจริงแล้วโดยโหลดผ่านสาย LAN (31 ธันวาคม 2026) แต่ยังไม่มีใครบันทึกภาพจอ และยังไม่มีใครลองจาก SD card** ทุกอย่างที่เขียนว่า "ควรเห็น" ในหน้านี้ มาจากเครื่องจำลอง (QEMU `raspi3ap`) และจากเอกสารของ chip
ถ้าบอร์ดทำไม่เหมือนที่เขียน ให้จดสิ่งที่เห็นจริง แล้วเขียนตอบใน [issue 1](https://github.com/nat-build-with-oracle/egg-os/issues/1)

## เตรียมของ

| ของ | ต้องมีไหม |
|---|---|
| Raspberry Pi 3 A+ (3 B และ 3 B+ ใช้ได้บางโปรแกรม ดูท้ายหน้า) | ต้องมี |
| SD card ที่ไม่มีข้อมูลสำคัญ แบ่ง partition แบบ **MBR** และ format เป็น **FAT32** | ต้องมี |
| จอ HDMI | ต้องมีตั้งแต่โปรแกรม 04 |
| สาย USB-UART 3.3 V (ห้ามใช้ 5 V) | ควรมี บอกได้มากที่สุดเมื่อมีอะไรผิด |
| ที่จ่ายไฟ 5 V 2.5 A | ควรมี ไฟไม่พอทำให้บอร์ดทำงานผิดแบบสุ่ม |

**ต้องเป็น MBR ไม่ใช่ GPT** โปรแกรม 08 เขียน block 9 และโปรแกรม 13 เขียน block 1 ของการ์ด บนการ์ดแบบ GPT สอง block นี้คือตารางของ partition
บน Mac เลือกใน Disk Utility: Scheme = Master Boot Record, Format = MS-DOS (FAT)

**สาย serial:** ขา 6 ของบอร์ด = GND, ขา 8 (GPIO 14, บอร์ดส่ง) ต่อกับ RX ของสาย, ขา 10 (GPIO 15, บอร์ดรับ) ต่อกับ TX ของสาย
ความเร็ว 115200 บน Mac: `screen /dev/tty.usbserial-XXXX 115200` เปิดไว้ **ก่อน** เปิดเครื่อง

**ทำการ์ด:** `just card 2` (หรือ `python3 programs/pi.py card 2`) ได้โฟลเดอร์หนึ่ง copy **ทุกไฟล์** ในโฟลเดอร์ลงการ์ด
ครั้งต่อไปเปลี่ยนแค่ `kernel8.img` ก็ได้ ยกเว้น 09 และ 13 ที่มีไฟล์ของตัวเองเพิ่ม

## ลองตามลำดับนี้

ลำดับนี้เริ่มจากโปรแกรมที่พึ่งของน้อยที่สุด ถ้าขั้นไหนไม่ผ่าน อย่าเพิ่งข้าม

| ลำดับ | โปรแกรม | จอ | ACT LED | serial | ถ้าไม่เห็น ให้สงสัย |
|---|---|---|---|---|---|
| 1 | `02` GPIO | สี่เหลี่ยมสีรุ้งของ firmware ค้างอยู่ (ปกติ โปรแกรมนี้ไม่แตะจอ) | ติดและดับสลับกันไม่หยุด จังหวะอาจเป็นเสี้ยววินาทีถึงหลายวินาที | ไม่มีอะไร | firmware, การ์ด, `config.txt` หรือบอร์ดเป็น 3 B |
| 2 | `04` จอ | พื้นสีน้ำเงิน สี่เหลี่ยมสีขาวตรงกลาง | ไม่กำหนด | ไม่มีอะไร | mailbox หรือ HDMI. โปรแกรมที่เปิด serial ก่อนจอ (`07`, `10`, `19-keyboard`, `21`) จะพิมพ์ `no picture from the firmware` ถ้า firmware ไม่ให้ภาพ |
| 3 | `05` ตัวอักษร | แถวสุดท้ายคือ `ready` เหนือขึ้นไปเป็นตัวเลข 0 ถึง 9 ซ้ำกันสองแถว แล้วจึงเป็น `line 100` เลื่อนจออาจใช้หลายวินาที เพราะยังไม่เปิด cache | | ไม่มีอะไร | เหมือนข้อ 2 |
| 4 | `03` serial | สีรุ้ง | | `Hello` | สายสลับ TX กับ RX, ไม่ได้ต่อ GND, ความเร็วผิด |
| 5 | `06` รับตัวอักษร | สีรุ้ง | | พิมพ์อะไร ได้ตัวนั้นกลับมา | สาย TX จากคอมพิวเตอร์ |
| 6 | `07` OS v1 | `OS v1` และ `>` พิมพ์ใน terminal ผลขึ้นบนจอ `help` ได้ `help, clear, echo` | | ไม่พิมพ์อะไรกลับ (ปกติ) | ข้อ 2 และ 5 |
| 7 | `11` | | | `EL2 _start 00080000 bss 00000000` | EL อื่นหรือ address อื่น: `config.txt` ไม่ได้ถูกอ่าน |
| 8 | `14` interrupt | | | `EL1` แล้วจุดละ 1 วินาที ตัวที่พิมพ์แทรกเข้ามา | ไม่มี `EL1`: การลง EL1. มี `EL1` แต่ไม่มีจุด: timer |
| 9 | `15` scheduler | | | `AAAA` และ `BBBB` สลับกันไม่หยุด | เห็นแต่ `A`: timer interrupt |
| 10 | `16` MMU | | | `mmu 1 cache 1`, `page 801000 same`, `0x403010 is 801010: 12345678`, `class 25 at 00404000` | หยุดก่อน `mmu`: page table หรือ cache |
| 11 | `17` system call | | | `hello from EL0` แล้ว `class 24 at 00080000` | เหมือนข้อ 10 |
| 12 | `12` bootloader | | | `Hello` | cache ของคำสั่งหลังย้ายโปรแกรม |
| 13 | `08` SD card **(เขียนลงการ์ด)** | | | `CMD8 1aa end 55aa type 0c block 9 wrong 000` (type เป็น `0b` ก็ได้) | ดูหัวข้อ SD card |
| 14 | `09` FAT32 | | | รายชื่อไฟล์ และจบด้วย `end, sum 0007eb25` | `no FAT32`: การ์ดไม่ใช่ MBR + FAT32 |
| 15 | `10` OS v2 **(เขียนลงการ์ด)** | `OS v2` พิมพ์ `write note.txt hello` ปิดเครื่อง เปิดใหม่ `cat note.txt` | | ไม่พิมพ์อะไรกลับ | ข้อ 13 และ 14 |
| 16 | `13` boot menu **(เขียนลงการ์ด)** | | | `a or b? a: Hello` ถ้าพิมพ์ `b`: `b: this is b, it works` และครั้งต่อไปใช้ b เอง | `not on the card`: ยังไม่ได้ copy `KERNELA.IMG`, `KERNELB.IMG` |
| 17 | `18-i2c` | | | ไม่มี sensor: `error 0000` ซ้ำ ๆ (ถูกต้อง). มี TMP105: อุณหภูมิ | ไม่มีบรรทัดเลย: controller ของ I2C |
| 18 | `18-spi` | | | ไม่มี chip ต่อ: `id 000000` หรือ `id ffffff`. มี flash: หมายเลขของมัน | |
| 19 | `19` USB keyboard | | | `device xxxx:yyyy class 3 keyboard` แล้วพิมพ์ได้ | ดูหัวข้อ USB |

`01` มีคำสั่งเดียว (`b .`) จึงไม่เห็นอะไรเลยบนบอร์ด ไม่ต้องลอง

## ถ้าไม่ขึ้นอะไรเลย

ดู ACT LED และจอ ตอนเปิดเครื่อง ก่อนถึง kernel ของเรา เป็นงานของ firmware

| เห็นอะไร | น่าจะเป็นอะไร |
|---|---|
| ไฟแดงไม่ติด (บอร์ดที่มีไฟแดง) หรือกะพริบ | ไฟเลี้ยง |
| ACT ไม่กะพริบเลย จอดำ | boot ROM ไม่เจอ `bootcode.bin`: การ์ดไม่ใช่ FAT32, ไม่ใช่ MBR, หรือไฟล์ไม่อยู่ชั้นบนสุด |
| ACT กะพริบยาว 0 สั้น 4 | ไม่เจอ `start.elf` |
| ACT กะพริบยาว 0 สั้น 7 | ไม่เจอ `kernel8.img` |
| สี่เหลี่ยมสีรุ้งค้าง กับโปรแกรมที่ควรวาดจอ | firmware ทำงานแล้ว แต่ kernel ไม่ได้เริ่ม หรือ mailbox ไม่ตอบ: ดู `config.txt` แล้วลอง `02` |
| รูปสายฟ้าที่มุมจอ | ไฟไม่พอ เปลี่ยนที่จ่ายไฟหรือสาย |
| สีน้ำเงินกลายเป็นสีน้ำตาลส้ม | แดงกับน้ำเงินสลับกัน (tag `0x48006` ใน `screen.h`) ถือว่าโปรแกรมรันได้แล้ว บอกเราด้วย |
| จอไม่มีสัญญาณ แต่ serial มีข้อความ | จอกับ HDMI: ลองจออื่น หรือเติม `hdmi_safe=1` ใน `config.txt` |

### serial

- ได้ตัวอักษรมั่ว: ความเร็วไม่ตรง โปรแกรมนับ 115200 จาก clock 48 MHz (`init_uart_clock` ใน `config.txt`)
- อยากเห็นข้อความของ firmware ก่อนถึง kernel: เติม `uart_2ndstage=1` ใน `config.txt`

### SD card (`sd.h` ยังไม่เคยคุยกับการ์ดจริง)

โปรแกรมรอไม่เกิน 1 วินาทีต่อขั้น อ่านหรือเขียนไม่ผ่าน 3 ครั้งก็เลิกใช้การ์ดจนกว่าจะเปิดเครื่องใหม่ (ทดสอบแล้วในเครื่องจำลอง: ไม่มีการ์ด และการ์ดที่ตอบ error)

| บรรทัดบน serial | ความหมาย |
|---|---|
| `CMD8 000 no card, or it does not answer` | การ์ดไม่ตอบเลย: การ์ดเสียบไม่สุด, ขา 48-53 หรือ clock |
| `CMD8 1aa no card, or it does not answer` | การ์ดตอบ CMD8 แต่ ACMD41 ไม่พร้อมใน 1 วินาที |
| `CMD8 1aa end 0000 ...` และ `the card gave an error` | อ่าน block 0 ไม่ผ่าน |
| `... type 0c block 9 wrong` เลขไม่ใช่ 000 และ `the card gave an error` | เขียนหรืออ่าน block 9 ไม่ผ่าน |
| `CMD8 000` แต่บรรทัดที่เหลือถูก | การ์ดรุ่นเก่าที่ไม่รู้จัก CMD8 (ปกติ) |
| หยุดที่ `CMD8 ` นานเกิน 10 วินาที | ไม่ควรเกิดแล้ว: จดไว้และบอกเรา |

ลองการ์ดอีกใบ (SDHC 8 ถึง 32 GB) ก่อนสรุปว่าโปรแกรมผิด clock ของการ์ดตั้งไว้ไม่เกิน 400 kHz ตลอด จึงช้ากว่าที่การ์ดทำได้

### USB (`19-usb.c`)

- ต้องเสียบ keyboard **ที่ช่องของบอร์ดโดยตรง** (3 A+) ไม่มีอะไรเสียบ โปรแกรมจะรอเงียบ ๆ
- โค้ดสำหรับ keyboard ความเร็วต่ำ (1.5 Mbit/s) มีแล้ว แต่เครื่องจำลองทดสอบไม่ได้
- ไม่มีบรรทัด `device` หรือได้ `0000:0000`: ไฟของ controller, port reset หรือ keyboard ตอบช้า ลอง keyboard ตัวอื่น

### USB LAN adapter (`20-network.c`)

ยังไม่เคยลองบนบอร์ดจริง ผ่านเฉพาะในเครื่องจำลอง

| adapter | ใช้ได้ไหม |
|---|---|
| Realtek RTL8152B, RTL8153 (`0bda:8152`, `0bda:8153`) | ควรได้ datasheet บอกว่ามี configuration แบบ CDC-ECM (หัวข้อ 6.1.1) โปรแกรมเลือกเอง ไม่ต้องมี driver |
| ASIX รุ่นใหม่ AX88179A, AX88772D | น่าจะได้ ASIX บอกว่ามี CDC-ECM |
| ASIX รุ่นเก่า AX88179 (bcdDevice 1.00), AX88772, A, B | ไม่ได้ ต้องมี driver ของตัวเอง |

- เสียบ adapter **ที่ช่องของบอร์ดโดยตรง** (3 A+) เสียบสาย LAN ก่อนเปิดเครื่อง
- ต้องมี DHCP server และ HTTP server โปรแกรมขอไฟล์ที่ DHCP บอกในช่อง boot file เป็น `http://1.2.3.4:8000/kernel.img` (เลข IP เท่านั้น) ถ้าไม่บอก จะขอ `/kernel.img` ที่ router port 8000
- ไฟล์ต้องมี CRC-32 ต่อท้าย 4 byte เหมือนโปรแกรม 13: ใช้ `KERNELA.IMG` จาก `just card 13` ได้
- ข้อความทั้งหมดออกที่ serial ไม่ขึ้นจอ

บรรทัดที่ควรเห็นตามลำดับ (ตัวเลขเปลี่ยนตามเครื่อง):

```
usb 0bda:8153 high speed, ECM is configuration 2, link up
mac …
ip … router …
GET http://…
got … byte, asked again 0 times
crc … ok
Hello
```

| เห็นอะไร | น่าจะเป็นอะไร |
|---|---|
| ไม่มีอะไรเลย | mailbox หรือ controller ของ USB ไม่ตอบ (หรือสาย serial: ลอง `03` ก่อน) |
| `no power for USB` | firmware ไม่เปิดไฟให้ controller |
| `nothing at the USB port` | adapter ไม่ติดใน 3 วินาที: ไฟไม่พอ หรือหัวเสียบ |
| `the USB port did not switch on` | port reset |
| `the device does not answer`, `no address`, `no device descriptor` | control transfer: ลอง adapter ตัวอื่น ถ้าเหมือนกันให้สงสัย FIFO หรือ clock ของ PHY |
| `full speed` ไม่ใช่ `high speed` | port reset ตกลงความเร็วสูงไม่ได้ อาจยังทำงานได้แต่ช้า |
| `this is a hub, …` | adapter อยู่หลัง hub: 3 B, 3 B+ หรือ adapter ที่มี hub ในตัว |
| `no CDC Ethernet (ECM) configuration` | adapter ต้องมี driver ของตัวเอง จดเลข `usb xxxx:yyyy` มาบอกเรา |
| `SET_CONFIGURATION refused`, `SET_INTERFACE refused`, `no MAC address` | adapter ไม่ทำตาม descriptor ของตัวเอง จดเลขมาบอกเรา |
| `link down` และ `no link: …` | สาย LAN หรือ switch รอไปแล้ว 10 วินาที |
| `link unknown` แล้วไปต่อ | interrupt endpoint ไม่เคยบอก ไม่ใช่ความผิดถ้าได้ IP |
| `no address by DHCP` | bulk transfer (data toggle, packet 512 byte, NYET), packet filter หรือไม่มี DHCP server: ดูที่ server ว่า DISCOVER มาถึงไหม ถ้ามาถึง ขาส่งใช้ได้และปัญหาอยู่ขารับ |
| `asked again` มากกว่า 0 บนสายที่ดี | มี frame หายใน USB บอกเราด้วยว่ากี่ครั้ง |
| `wrong sum` | ไฟล์ไม่มี CRC-32 ต่อท้าย หรือข้อมูลเสียระหว่างทาง |

### USB keyboard หลัง hub (`19-keyboard.c`)

ยังไม่เคยลองบนบอร์ดจริง ส่วน split transaction (hub ความเร็วสูง กับ keyboard ความเร็ว full หรือ low) เคยรันกับแบบจำลองที่เราเขียนตาม USB 2.0 บทที่ 11 เท่านั้น
ทำการ์ดด้วย `just card 19-keyboard` ข้อความขึ้นทั้งบนจอและ serial ลองทีละขั้น

| ขั้น | เสียบอะไร | ควรเห็น | ใช้ส่วนไหน |
|---|---|---|---|
| 1 | 3 A+: keyboard ที่ช่องของบอร์ด | `port 1 xxxx:yyyy low speed keyboard` (หรือ `full speed`) แล้วพิมพ์ได้ | low speed ไม่มี split |
| 2 | 3 A+: hub USB 2.0 แล้ว keyboard หลัง hub | `port 1 ... high speed hub` แล้ว `port 1.N ... low speed split keyboard` แล้วพิมพ์ได้ | split |
| 3 | 3 B: ไม่เสียบอะไร | `port 1 0424:9514 high speed hub` และ `port 1.1 0424:ec00 high speed not used` (LAN) | hub บนบอร์ด |
| 4 | 3 B หรือ 3 B+: keyboard ช่องไหนก็ได้ | บรรทัดที่มี `split keyboard` แล้วพิมพ์ได้ บน 3 B+ มี hub สองชั้น ชื่อ port จึงยาวกว่า | split |
| 5 | กดค้าง 2 วินาทีแล้วปล่อย, พิมพ์เร็ว ๆ 1 นาที | ตัวอักษรซ้ำแล้วหยุดเมื่อปล่อย ไม่มีตัวหาย | จังหวะ microframe |
| 6 | ถอด แล้วเสียบใหม่ 5 ครั้ง | `port ... gone` แล้วบรรทัด keyboard กลับมาทุกครั้ง | `CLEAR_TT_BUFFER` และ reset ของ port |

| เห็นอะไร | สงสัยอะไร |
|---|---|
| `USB keyboard` แล้วเงียบ ทั้งที่เสียบอยู่ | port ของ controller ไม่เห็นอุปกรณ์: ไฟ 5 V หรือ PHY (`usb_on`) |
| ไม่มีแม้แต่ `USB keyboard` | ค้างใน `usb_on`: `no power for USB` คือ firmware ไม่เปิดไฟ ไม่มีข้อความคือ reset ของ controller |
| `port 1 does not answer` ซ้ำทุกวินาที | การคุยแบบไม่มี split ผิด: ลองขั้น 1 ด้วย keyboard อื่น |
| hub ขึ้น แต่ `port 1.N does not answer` 3 ครั้ง | split ของ control: field ใน HCSPLT หรือลำดับ start, complete (`once` ใน `usb.h`) |
| บรรทัด `split keyboard` ขึ้น แต่พิมพ์แล้วไม่มีอะไร | split ของ interrupt: microframe ผิด หรือ hub ส่ง report มาเป็นสองส่วน (MDATA) ซึ่งเรายังไม่ต่อให้ ลอง keyboard full speed เทียบกับ low speed |
| ตัวอักษรซ้ำไม่หยุดหลังปล่อย จนกดปุ่มอื่น | report ตอนปล่อยหายหนึ่งครั้ง (data toggle ไม่ตรง) จดว่าเกิดบ่อยแค่ไหน |
| ใช้ได้ แล้ว keyboard เงียบไปเอง | ดูว่ามี `gone` ไหม: มี คือ hub ปิด port เอง (สัญญาณรบกวนหรือไฟ) ไม่มี คือ driver |

ส่งข้อความทั้งหมดจาก serial ชื่อรุ่นของบอร์ด hub และ keyboard มาด้วยเสมอ

## บอร์ด 3 B และ 3 B+

- 3 B: ACT LED ไม่ได้อยู่ที่ GPIO 29 โปรแกรม `02` จึงไม่เห็นผล เริ่มที่ `04`
- ทั้งสองรุ่น: ช่อง USB อยู่หลัง hub โปรแกรม `19` จะเห็น hub และตอบว่า `no keyboard`

## ไม่เขียนการ์ด: โหลดผ่านสาย LAN

สำหรับคนที่มี boot loader ของเราที่โหลด kernel ผ่าน network อยู่บนบอร์ดแล้ว คือ [net-boot-pi](https://github.com/nat-build-with-oracle/egg-os-systems/tree/main/bare-metal/net-boot-pi) ซึ่งเปิด source แล้ว ใช้ `tools/pack.py` ในนั้นลงลายเซ็น

```
just lan 4 NAME          โฟลเดอร์ที่มี kernel และ plan ที่ยังไม่ได้ sign; NAME ต้องตรงกับ boot.txt
just lan 7 NAME off      ไม่เปิด watchdog สำหรับโปรแกรมที่ต้องพิมพ์โต้ตอบ
```

- loader เริ่ม kernel ที่ `0x80000` ใน EL2 ปิด MMU และ cache เหมือน firmware โปรแกรม 05 กับ 07 เริ่มผ่าน loader บน Pi 3 A+ ตัวจริงแล้ว (31 ธันวาคม 2026) โดยไม่ต้องแก้ และ watchdog พาบอร์ดกลับเอง ตัวอื่นคาดว่าได้ แต่ยังไม่ได้ลอง ส่วน 01 เติม 0 ให้ครบ 64 byte
- ถ้าเปิด watchdog โปรแกรมที่ไม่ได้หยุดมันจะถูก reset หลัง 15 วินาที แล้วบอร์ดกลับไปที่ loader เอง ใช้ลองครั้งแรกได้ดี
- โปรแกรมที่ไม่วาดจอ จอจะยังเป็นภาพของ loader (ปกติ)
- `08`, `10-files`, `10-tree`, `13-menu`, `13-reset`, `21` **เขียนลงการ์ดที่เสียบอยู่ คือการ์ดของ loader** อย่ารันโดยไม่ตั้งใจ
- ถ้า loader เก็บระบบไว้บนการ์ด (`keep`) ให้ตั้ง `keep = no` ก่อน
- `19`: ช่อง USB มี LAN adapter เสียบอยู่ โปรแกรมจะเห็น adapter ไม่ใช่ keyboard
