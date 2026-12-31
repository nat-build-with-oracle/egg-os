"""fat32.py: makes a small FAT32 card in memory and judges one: every chain, every name, every byte. Written from Microsoft's
"FAT32 File System Specification" (fatgen103); it shares no code with programs/fat.h, so the same mistake is not made twice"""
import struct

END = 0x0FFFFFFF
def short(name):
    a, _, b = name.upper().partition("."); return a.encode().ljust(8) + b.encode().ljust(3)

class Card:
    """blocks: {number: 512 byte}; what is not there is zeros. per: blocks in a cluster. end: behind the partition; the card has 8 blocks more"""
    FIRST, RESERVED = 64, 32
    def __init__(self, clusters=65600, per=1, kind=0x0C):
        self.per, self.clusters = per, clusters; self.length = (clusters + 2 + 127) // 128
        self.fat = self.FIRST + self.RESERVED; self.data = self.fat + 2 * self.length
        self.end = self.data + clusters * per; self.size = self.end + 8; self.blocks = {}; self.table = [0] * (clusters + 2); self.free = 3
        self.table[0], self.table[1], self.table[2] = 0x0FFFFFF8, END, END
        self.dirs = {"": [2]}; self.items = {"": []}
        m = bytearray(512); m[446:462] = bytes([0, 0xFE, 0xFF, 0xFF, kind, 0xFE, 0xFF, 0xFF]) + struct.pack("<II", self.FIRST, self.end - self.FIRST); m[510:] = b"\x55\xaa"; self.blocks[0] = bytes(m)
        b = bytearray(512); b[0:11] = b"\xeb\x58\x90EGGTEST "
        struct.pack_into("<HBHBHHBHHHII", b, 11, 512, per, self.RESERVED, 2, 0, 0, 0xF8, 0, 63, 255, self.FIRST, self.end - self.FIRST)
        struct.pack_into("<IHHIHH", b, 36, self.length, 0, 0, 2, 1, 6); b[66] = 0x29; b[71:90] = b"NO NAME    FAT32   "; b[510:] = b"\x55\xaa"
        self.blocks[self.FIRST] = self.blocks[self.FIRST + 6] = bytes(b)
    def place(self, c): return self.data + (c - 2) * self.per
    def take(self, n):                                      # n clusters in one chain
        got = list(range(self.free, self.free + n)); self.free += n
        for a, b in zip(got, got[1:] + [END]): self.table[a] = b
        return got
    def put(self, clusters, data):
        for i in range(0, len(data), 512): self.blocks[self.place(clusters[i // 512 // self.per]) + i // 512 % self.per] = data[i:i + 512].ljust(512, b"\0")
    def entry(self, name, kind, first, size): return struct.pack("<11sB8sHHHHI", name, kind, bytes(8), first >> 16, 0, 0x5E21, first & 0xFFFF, size)
    def file(self, path, data, clusters=None):
        folder, _, name = path.rpartition("/"); c = clusters or (self.take((len(data) + 512 * self.per - 1) // (512 * self.per)) if data else [0]); self.put(c, data)
        self.items[folder].append(self.entry(short(name), 0x20, c[0], len(data))); return c
    def folder(self, path):
        up, _, name = path.rpartition("/"); c = self.take(1); self.dirs[path] = c; parent = 0 if not up else self.dirs[up][0]
        self.items[path] = [self.entry(b".".ljust(11), 0x10, c[0], 0), self.entry(b"..".ljust(11), 0x10, parent, 0)]; self.items[up].append(self.entry(short(name), 0x10, c[0], 0))
    def fill(self, leave, name="FILL.BIN"):                 # one big file takes all but so many clusters
        c = self.take(self.clusters + 2 - self.free - leave); self.items[""].append(self.entry(short(name), 0x20, c[0], len(c) * 512 * self.per)); return c
    def done(self):                                         # the directories, the FAT and the count of free clusters go onto the card
        for path, items in self.items.items():
            c = self.dirs[path]; raw = b"".join(items); need = max(1, -(-len(raw) // (512 * self.per)))
            if need > len(c): more = self.take(need - len(c)); self.table[c[-1]] = more[0]; c += more
            self.put(c, raw)
        self.write_table()
        for c in range(self.free, min(self.free + 80, self.clusters + 2)): self.put([c], (b"what a deleted file left here. " * 17)[:512] * self.per)      # free is not the same as empty
        i = bytearray(512); struct.pack_into("<I", i, 0, 0x41615252); struct.pack_into("<IIII", i, 484, 0x61417272, self.table.count(0), 0xFFFFFFFF, 0); i[508:] = b"\0\0\x55\xaa"; self.blocks[self.FIRST + 1] = bytes(i)
        return self
    def write_table(self):
        raw = struct.pack(f"<{len(self.table)}I", *self.table).ljust(self.length * 512, b"\0")
        for k in range(2):
            for i in range(self.length):
                part = raw[i * 512:i * 512 + 512]
                if any(part) or self.fat + k * self.length + i in self.blocks: self.blocks[self.fat + k * self.length + i] = part
    def save(self, path, changes=()):
        blocks = {**self.blocks, **dict(changes)}
        with open(path, "wb") as f:
            f.truncate(self.size * 512)
            for n in sorted(blocks): f.seek(n * 512); f.write(blocks[n])

class Found:
    """what a computer would find on it: files {path: bytes}, folders, and what is wrong.
    loss: a chain that is not the file any more, or two files in one place. untidy: room is lost or a computer's fsck asks, but no byte of a file is in danger"""
    def __init__(self, card, changes=()):
        self.card, self.b = card, {**card.blocks, **dict(changes)}; self.files, self.folders, self.loss, self.untidy, self.owner, self.first = {}, set(), [], [], {}, {}
        one, two = (self.read(card.fat + k * card.length, card.length) for k in range(2)); self.t = struct.unpack(f"<{card.length * 128}I", one)
        if one != two: self.untidy.append("the two copies of the FAT differ")
        self.folder("", 2, 2)
        lost = sum(1 for c in range(2, card.clusters + 2) if (self.t[c] & END) and c not in self.owner)
        self.lost = lost
        if lost: self.untidy.append(f"{lost} clusters belong to nobody")
        said = struct.unpack_from("<I", self.b.get(card.FIRST + 1, bytes(512)), 488)[0]; free = sum(1 for c in range(2, card.clusters + 2) if not self.t[c] & END)
        if said not in (0xFFFFFFFF, free): self.untidy.append("the count of free clusters is wrong")
    def read(self, n, count): z = bytes(512); return b"".join(self.b.get(k, z) for k in range(n, n + count))
    def chain(self, first, name):                           # also when it is shared: then two names show the same text, as a computer would show it
        c, out, seen, shared = first, [], set(), None
        while True:
            if not 2 <= c < self.card.clusters + 2: self.loss.append(f"{name}: the chain leads to {c:x}"); return out
            if c in seen: self.loss.append(f"{name}: the chain is a circle"); return out
            other = self.owner.setdefault(c, name)
            if other != name and other != shared: shared = other; self.loss.append(f"{name} and {other} share clusters")
            out.append(c); seen.add(c); n = self.t[c] & END
            if n >= 0x0FFFFFF8: return out
            if not n: self.loss.append(f"{name}: the chain leads into a free cluster"); return out
            c = n
    def folder(self, path, first, up):
        if path.count("/") > 12: self.loss.append(f"{path}: a directory leads into itself"); return
        chain = self.chain(first, path or "the root"); raw = b"".join(self.read(self.card.place(c), self.card.per) for c in chain); long, seen = [], set()
        for i in range(0, len(raw), 32):
            e = raw[i:i + 32]
            if not e[0]: break
            if e[0] == 0xE5:
                if long: self.untidy.append(f"half a long name in {path or 'the root'}"); long = []
                continue
            if e[11] & 0x3F == 0x0F: long.append(e); continue
            if e[11] & 8: long = []; continue
            total = 0
            for x in e[:11]: total = ((total >> 1 | total << 7) + x) & 255
            name = e[:8].decode("latin1").rstrip() + ("." + e[8:11].decode("latin1").rstrip() if e[8:11].strip() else "")
            if long:
                if [x[0] & 0x1F for x in long] == list(range(len(long), 0, -1)) and long[0][0] & 0x40 and all(x[13] == total for x in long):
                    name = b"".join(x[1:11] + x[14:26] + x[28:32] for x in reversed(long)).decode("utf-16le", "replace").split("\0")[0]
                else: self.untidy.append(f"half a long name in {path or 'the root'}")
                long = []
            c, size = struct.unpack("<H", e[20:22])[0] << 16 | struct.unpack("<H", e[26:28])[0], struct.unpack("<I", e[28:32])[0]
            if e[:2] in (b". ", b".."):
                if c != (first if e[:2] == b". " else 0 if up == 2 else up): self.untidy.append(f"{path}: {name} leads to {c:x}")
                continue
            full = f"{path}/{name}" if path else name
            if name.upper() in seen: self.loss.append(f"two entries are called {full}")
            seen.add(name.upper())
            if e[11] & 0x10: self.folders.add(full); self.folder(full, c, first); continue
            self.first[full] = c; got = self.chain(c, full) if c else []; need = -(-size // (512 * self.card.per))
            if len(got) < need: self.loss.append(f"{full}: {size} byte, but only {len(got)} clusters")
            if len(got) > need: self.untidy.append(f"{full}: more clusters than its size needs")
            self.files[full] = b"".join(self.read(self.card.place(x), self.card.per) for x in got)[:size]
        if long: self.untidy.append(f"half a long name in {path or 'the root'}")
