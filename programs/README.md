# The programs

Each one shows that a part of [the course](../course/README.md) can be done, in as few lines as we could. They are proofs, not lessons.

```
python3 pi.py prove          build all and talk to each in the emulator, about a minute
python3 pi.py prove 14 16    only these
python3 pi.py run 7          one program; this terminal is its serial line. Stop: Ctrl-A, then X
python3 pi.py run 7 screen   the same, with its monitor in a window: type into the terminal, read in the window
python3 pi.py card 7         a folder with everything an SD card for the real board needs
python3 pi.py lan 7 NAME     a folder for a network boot loader: the kernel and an unsigned plan
python3 pi.py dis 1          its instructions
```

They run in QEMU (`raspi3ap`, the Raspberry Pi 3 A+), on a Mac and on Linux. An older QEMU has no I2C and no SPI: these two are skipped then.

| program | size | what came back **in the emulator**, 31 Dec 2026 |
|---|---|---|
| `00-check.c` | 52 KB | **the first one for a real board**: one screen that says what the board is and what of it answers, line by line with OK or NOT and the reason. It only reads the card. With no card, a broken partition table, a silent firmware, silent or missing controllers, no timer interrupt, a low voltage or a silent hub on a 3 B, those lines say NOT and the others go on. [The picture](../pictures/00-check.png) |
| `01-kernel.S` | 4 byte | one instruction runs at 0x80000, at EL2 |
| `02-gpio.S` | 68 byte | GPIO 29 is an output; the program sees its level become 1 in GPLEV0, and goes on |
| `03-uart.S` | 176 byte | `Hello` on the serial line |
| `04-framebuffer.c` | 1.5 KB | the firmware answers, pitch 2560, 640 x 480; 0x2060C0 is shown as rgb(32, 96, 192). A firmware that gives no picture: said on the serial line, and the kernel is not written over |
| `05-console.c` | 4.0 KB | 100 lines, and one longer than the screen: read back off the picture letter by letter, the last 60 rows are there |
| `05-thai.c` | 21 KB | Thai from UTF-8 in cells of 10 x 22: marks above, below and stacked, SARA AM, backspace, broken bytes. `echo สวัสดี` is on the screen: every cell is compared with `thai-font.h` |
| `06-keyboard.S` | 160 byte | typed `cat`, came back `cat` |
| `07-shell.c` | 5.5 KB | OS v1: `help`, `echo hi there` with two letters taken back, an unknown command, `clear` |
| `08-sdcard.c` | 5.8 KB | reads block 0, writes block 9 and reads it back; the computer outside finds it in the image. No card, or a card that gives an error: it says so and does not hang |
| `09-fat32.c` | 7.7 KB | a card formatted and filled by a Mac: both files, and the one of 6000 byte over clusters 6 and 7, sum right. A chain that goes in a circle ends with `broken chain` |
| `10-files.c` | 15 KB | OS v2: `write note.txt …`, power off, power on, `cat note.txt`. The computer outside reads the same, and its `fsck` says clean. No place in the directory: refused, and no cluster is lost |
| `10-tree.c` | 31 KB | `ls`, `cd`, `pwd`, `mkdir`, `rm`, `rmdir`, `cat`, `write`, `cp`, `mv` with long names (Thai too) and directories inside directories; the computer reads every name and byte back and its `fsck` says clean. Start it with `pi.py run 10-tree`; the code is in `tree.h` |
| `11-level.c` | 1.3 KB | EL2, `_start` at 0x80000, and a variable in .bss is 0 although 0xDEADBEEF was there before |
| `12-bootloader.S` | 296 byte | moved itself from 0x80000 to 0x1000000, put program 03 at 0x80000 and started it: `Hello` |
| `13-menu.c` | 7.1 KB | nobody types: kernel A. B has one wrong bit: A. B hangs: the watchdog resets the board after 5.0 s, then A (QEMU 11.2). B works: from then on B |
| `13-reset.c` | 5.0 KB | `k` keeps a mark on the card. `r` restarts by the watchdog: still kept. `f` forgets it, reads that back, and restarts: nothing kept |
| `14-interrupt.c` | 5.5 KB | EL1; the timer counts seconds while typed letters come in, both by interrupt |
| `15-scheduler.c` | 5.4 KB | two tasks that never give way change about 90 times in a second |
| `16-mmu.c` | 9.6 KB | MMU and caches on, the UART still works; written at 0x403010, read at 0x801010; the page after it gives a data abort (class 25) |
| `17-syscall.c` | 6.1 KB | a program in EL0 prints through `svc`; reading the kernel's memory from there is refused (class 24) |
| `18-i2c.c` | 1 KB | a TMP105 at address 0x48: `0000` at 0 degrees, `1900` at 25 |
| `18-spi.c` | 1 KB | a flash memory answers with its number, EF 40 14 |
| `21-egg.c` | 28 KB | OS v4, one kernel: EL1, MMU and caches, keyboard by interrupt, a clock and the shell as tasks, `ls`, `cat`, `write` (still there after power off), and `run NAME` for a program from the card in EL0 with its own address space. The programs of `egg-user/`: one prints by system call, one is stopped for reading the kernel, one never gives way until Ctrl-C |
| `19-usb.c` | 4.1 KB | a USB keyboard at the port of the board, with no other driver: port reset, descriptors, address, reports; typed `hello usb`, came `hello usb` |
| `19-keyboard.c` | 13 KB | keyboards through a hub and a hub behind a hub (`usb.h`): Shift, symbols, key repeat, unplug and plug in again. Its split transactions run against a model of the controller and of a high speed hub (in `pi.py`): lost answers, NAK, ERR, a late result, `CLEAR_TT_BUFFER`. `run 19` still starts the simple one; this one: `run 19-keyboard` |
| `20-network.c` | 18 KB | a USB LAN adapter (CDC-ECM): it waits for the link, DHCP, then a kernel of 40 KB by HTTP, CRC-32 right, started. Also over a wire that loses, turns round and damages frames and sends a false RST. A wrong sum or a wrong length: nothing is started. The same `net-usb.h` against an RTL8153 at high speed that the proof plays itself (`REALTEK` in `pi.py`), because QEMU has no such adapter: second configuration, late link, NYET, damaged packets |

What they share: `start.S` (core 0, stack, .bss), `pi.h` (registers, UART, down to EL1), `screen.h` with `font.h`, `line.h`, `shell.h`, `sd.h`, `fat.h`, `usb.h`, `boot.h`, `vectors.inc`, `irq.h`, `mmu.h`, `net-usb.h`, `net-ip.h`, `net-tcp.h`. For Thai: `utf8.h`, `thai-screen.h`, `thai-line.h` and `thai-font.h`, which `../tools/thai-font.py` makes.

**What `10-tree` does not do, seen in the emulator only:**

- `mv` writes the new name before it takes the old one away. A power cut in between leaves two names for the same clusters. For that time the card is marked as "not put away properly" (bit 27 of FAT entry 1). A kernel that finds this mark says so at the start and gives no cluster back, so `rm` of one name does not harm the other. The room comes back, and the mark goes, when the computer's `fsck` has repaired the card. A computer that did not eject the card leaves the same mark. A directory that was moved may still have the old `..` then.
- A power cut may leave clusters that belong to no file, or long entries that belong to no name. No old file is lost by them; `fsck` cleans them up.
- A card that gives an error three times is given up: everything reads as zeros, nothing more is written until the next start, and the shell says so.
- `cat` and `cp` take files up to 64 KB. The screen shows a letter that the font lacks as `?`; the serial line gets the name as it is.
- Capital and small are the same only for A to Z.

**05-console and 07-shell have started on a real Pi 3 A+ (31 December 2026, over the LAN by net-boot-pi, before the changes for real boards of the same day); the monitor was not photographed. The others have not been on a board yet.** The order for a first try, and what each failure points to: [REAL-BOARD.md](REAL-BOARD.md) (Thai). What is different there, as far as we know:

- `config.txt` needs `arm_64bit=1`, `kernel=kernel8.img` and `kernel_address=0x80000`: by itself the firmware puts a 64-bit kernel at 0x200000, QEMU puts it at 0x80000. `pi.py card` writes it.
- Bluetooth uses the same UART through GPIO 32 and 33, so the programs make inputs of these two.
- The LED can be seen: GPIO 29 is the ACT LED of the 3 A+, on at 1 (`bcm2837-rpi-3-a-plus.dts` in Linux). Other boards have it elsewhere.
- USB: `19-usb.c` is the short one: it asks the firmware for the power, sets the FIFOs and waits for the plug, and takes a keyboard at the port of the board itself. `19-keyboard.c` has hubs, low speed and split transactions, too. No real keyboard or hub has been tried with either, and the emulator has no such devices: the lines for splits have run only against a model that we wrote after the USB 2.0 specification, chapter 11.
- The serial line: pin 15 is pulled up, so an open RX does not read as zeros.
- Network: 20 looks for a CDC-ECM configuration. By their data sheets RTL8152 and RTL8153 have one beside Realtek's own, so they should need no driver; the first AX88179 has none. On a 3 B or 3 B+ the adapter sits behind a hub, and 20 does not go through hubs. No real adapter has been tried.
- `sd.h` has never spoken to a real card. **Use one without anything on it that you need.**

**Learned:**

- QEMU 11.0.2 and USB: its hub is full speed only and its keyboard is full or high speed, never low. The controller does not look at the low speed bit, at HCSPLT (split transactions) or at the odd frame bit. So in the emulator the hub driver runs, but the split and low speed lines in `usb.h` do not. `pi.py prove 19-keyboard` runs them against a model instead. The model knows the rules of the specification, not the faults of a real chip: only a real board can show those.
- A transfer to a device that was unplugged may never end (in QEMU it never does): wait with a time limit, then stop the channel.
- Without the tag 0x48006 for the order of the colours, 0x2060C0 came out as rgb(192, 96, 32): red and blue had changed places.
- The emulator takes a byte for I2C only after the transfer was started. On the board both orders are allowed, so: start first.
- QEMU up to 11.1 resets the board at the moment the watchdog is started; from 11.2 on it counts.
- It puts the SD card at the EMMC controller from the start; on the board pins 48 to 53 have to be set to ALT3 for that, as the program does.
