#!/usr/bin/env python3
"""site.py            writes index.html, the page at nat-build-with-oracle.github.io/egg-os, from site/template.html, COURSE.md and what stands here
site.py --check    says whether index.html is still that"""
import html, json, os, re, sys, zlib
sys.dont_write_bytecode = True; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from toc import read
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); os.chdir(root); _, _, loops = read("COURSE.md"); e = html.escape
REPO = "https://github.com/nat-build-with-oracle/egg-os"; ORG = "https://github.com/Soul-Brews-Studio/"; RAW = "https://raw.githubusercontent.com/"; ALL = REPO + "-systems/tree/main/"; EMU, DRAWN, STORY = "ภาพ: เครื่องจำลอง", "ภาพ: วาดไว้ตอนออกแบบ", REPO + "/blob/main/STORY.md"
GIF = {n: RAW + p for n, p in {"rpi-vnc-boot": "wiki/Soul-Brews-Studio/rpi-vnc-boot/gallery/power-on.gif", "rpi-vnc-openwrt": "Soul-Brews-Studio/rpi-vnc-openwrt/pictures/power-on.gif", "rpi-vnc-baremetal": "wiki/Soul-Brews-Studio/rpi-vnc-baremetal/gallery/power-on.gif", "flow-os-pi": "Soul-Brews-Studio/flow-os-pi/main/docs/orb.jpg", "flow-os-wasm": "Soul-Brews-Studio/flow-os-wasm/main/web/og.jpg", "thai-stt-esp32": "laris-co/thai-stt-esp32/main/docs/listening.png"}.items()}
S = "pictures/systems/"; D = "pictures/story/"; L = "course/pictures/large/"

# The times are those of the commits, Thai time. (time, title, text, picture, what the picture is, link, its words, large picture)
MOMENTS = [
 ("12-26 14:00", "Raspberry Pi ที่เป็นแค่จอ", "จุดเริ่มต้นคือความต้องการเล็ก ๆ: เปิดเครื่องแล้วเห็นจอของคอมพิวเตอร์อีกเครื่องทันที ข้างใต้ยังเป็น Linux เต็มตัว", GIF["rpi-vnc-boot"], EMU, ORG + "rpi-vnc-boot", "ดู rpi-vnc-boot"),
 ("12-27 04:58", "ระบบแรกที่ไม่มี Linux", "Flow OS วาดลูกกลมที่ขยับตามเสียง และคุม USB, Ethernet, Wi-Fi เอง โดยใช้ library ชื่อ Circle", GIF["flow-os-pi"], EMU, ORG + "flow-os-pi", "ดู flow-os-pi"),
 ("12-27 07:10", "ถอดเสียงภาษาไทยบน ESP32", "ครั้งแรกบนชิปจริง: เสียงพูด 10.3 วินาที ถอดเป็นข้อความเสร็จใน 2.24 วินาที", GIF["thai-stt-esp32"], "ภาพ: จอของโปรแกรมรุ่นที่เผยแพร่", "https://github.com/laris-co/thai-stt-esp32", "ดู thai-stt-esp32"),
 ("12-27 15:48", "ระบบเดียวกันในเบราว์เซอร์", "โค้ด C ของ Flow OS รันเป็น WebAssembly เปิดหน้าเว็บแล้วพูดได้เลย", GIF["flow-os-wasm"], "ภาพ: เบราว์เซอร์", "https://soul-brews-studio.github.io/flow-os-wasm/", "ลอง Flow OS ในเบราว์เซอร์"),
 ("12-27 22:02", "งานเดิมบน OpenWrt", "Linux ขนาดเล็กที่ใช้ในเราเตอร์ ทั้งระบบดาวน์โหลดแค่ 13 MB", GIF["rpi-vnc-openwrt"], EMU, "https://soul-brews-studio.github.io/rpi-vnc-openwrt/", "ลองในเบราว์เซอร์"),
 ("12-28 12:03", "ไข่ใบแรก สามทาง", "โปรแกรมเดียวกันในสามแบบ: Linux เต็ม, OpenWrt และไม่มี OS เลย ไข่ขึ้นบนจอ แตก แล้วลูกเจี๊ยบออกมา", D + "3-three-ways.jpg", DRAWN, ORG + "board-os-template", "ดู board-os-template"),
 ("12-28 12:58", "First light", "Flow OS เริ่มทำงานบน Raspberry Pi 3 A+ ตัวจริงเป็นครั้งแรก เราวาดภาพนี้ไว้ในชั่วโมงเดียวกัน ชื่อ Egg OS มาจากไข่ใบนี้", D + "2-first-light.jpg", DRAWN, STORY, "อ่านเรื่องเต็ม"),
 ("12-28 13:32", "Cat Lab OS กับ Wi-Fi USB", "จอแสดง IP address ตัวใหญ่ให้อ่านได้จากไกล แล้ว desktop ก็ขึ้นมา", S + "cat-lab-wifi-stick.jpg", EMU, STORY + "#8-cat-lab-wifi-stick", "ดูขั้นตอน"),
 ("12-28 14:46", "Bootloader ของเราเอง", "บนบอร์ดจริง มันโหลดระบบผ่าน Wi-Fi USB และผ่านสาย LAN ได้ จากนั้นเปลี่ยนระบบได้โดยไม่ต้องเขียน SD card ใหม่", S + "net-boot-pi.jpg", EMU, STORY + "#9-net-boot-pi", "ดูขั้นตอน"),
 ("12-28 14:57", "เบราว์เซอร์ให้ AI ใช้", "Raspberry Pi ตัวจริงเปิดเบราว์เซอร์ แล้ว AI agent สั่งงานผ่านสาย LAN", S + "browser-linux.jpg", EMU, STORY + "#13-browser-linux", "ดูขั้นตอน"),
 ("12-28 16:58", "WebAssembly โดยไม่มี Linux", "โปรแกรมจาก Rust และ C รันบน Raspberry Pi จำลอง ภาพนี้วาดโดยโปรแกรมหนึ่งในนั้น", S + "wasi-pi.jpg", EMU, STORY + "#10-wasi-pi", "ดูขั้นตอน"),
 ("12-28 18:35", "กดปุ่มแล้วพูด", "เสียงไปที่คอมพิวเตอร์ในบ้าน ข้อความกลับมาขึ้นจอ คืนเดียวกันนั้นลองบนบอร์ดจริงได้", S + "voice-pi.jpg", EMU, STORY + "#12-voice-pi", "ดูขั้นตอน"),
 ("12-28 18:58", "Hatcher OS", "รับและส่งข้อความ MQTT โดยไม่มี Linux", S + "hatcher-os.jpg", EMU, STORY + "#11-hatcher-os", "ดูขั้นตอน"),
 ("12-29 06:48", "พูดกับบอร์ด แล้ว AI ตอบ", "พูดเป็นภาษาไทย คำตอบขึ้นข้างลูกกลม วันนั้นเราลองบนบอร์ดจริงได้ คำตอบในภาพเป็นข้อความทดสอบ", S + "claw-pi.jpg", EMU, STORY + "#14-claw-pi", "ดูขั้นตอน"),
 ("12-30 00:43", "ชิปกราฟิกวาดเอง", "บน OpenWrt ชิปกราฟิกของ Raspberry Pi เป็นตัววาดลูกกลม ได้ราว 60 ภาพต่อวินาที", D + "4-talk-to-the-pi.jpg", DRAWN, STORY + "#15-claw-openwrt-และ-openwrt-gpu", "ดูขั้นตอน"),
 ("12-31 08:39", "ถ้าเริ่มใหม่จากศูนย์", "เราเขียนสารบัญหลักสูตร: ต้องเข้าใจอะไรบ้าง ถ้าจะเขียน OS เองทั้งหมด", "pictures/chapters.jpg", DRAWN, REPO + "/tree/main/course", "เปิดหลักสูตร"),
 ("12-31 08:54", "Bootloader ทีละขั้น", "แยก bootloader ของเราออกเป็น 13 ขั้น ตั้งแต่เปิดเครื่องจนระบบเริ่ม", D + "5-bootloader.jpg", DRAWN, STORY, "อ่านเรื่องเต็ม", L + "bootloader.png"),
 ("12-31 10:07", "โค้ดจริงข้างทุกหัวข้อ", "ผังของแต่ละหัวข้อชี้ไปที่บรรทัดของโค้ดที่ทำสิ่งนั้น", "course/pictures/03-bus-2-code.png", "ภาพ: บทที่ 3 Bus", REPO + "/blob/main/course/03-bus.md", "อ่านบทที่ 3", L + "03-bus.png"),
 ("12-31 10:48", "Egg OS", "ระบบปฏิบัติการสำหรับ Raspberry Pi 3 ที่เราเขียนเองตั้งแต่คำสั่งแรก ไม่มี Linux ไม่มี library พร้อมหลักสูตรภาษาไทย 20 บท", "pictures/os-v2.png", EMU + " รัน programs/10-files.c", REPO, "ดูโค้ดบน GitHub"),
 ("12-31 15:17", "บอร์ดถาม AI เอง", "agent บน Raspberry Pi ตัวจริงถาม GLM-5.4 ตรงผ่านอินเทอร์เน็ต ไม่มีคอมพิวเตอร์ของเราอยู่ตรงกลาง คำถามสั้นได้คำตอบใน 5 วินาที", D + "4-talk-to-the-pi.jpg", DRAWN, STORY + "#15-claw-openwrt-และ-openwrt-gpu", "ดูขั้นตอน"),
]
SYSTEMS = [ # name, what, picture, source
 ("Egg OS", "เริ่มจากคำสั่งแรก ไม่มี Linux ไม่มี library", "pictures/egg-v4.png", REPO),
 ("rpi-vnc-boot", "จอ VNC บน Raspberry Pi OS", GIF["rpi-vnc-boot"], ORG + "rpi-vnc-boot"), ("rpi-vnc-openwrt", "จอ VNC บน OpenWrt ขนาด 13 MB", GIF["rpi-vnc-openwrt"], ORG + "rpi-vnc-openwrt"), ("rpi-vnc-baremetal", "จอ VNC แบบไม่มี Linux", GIF["rpi-vnc-baremetal"], ORG + "rpi-vnc-baremetal"),
 ("flow-os-pi", "พูด แล้วเห็นเป็นข้อความภาษาไทย", GIF["flow-os-pi"], ORG + "flow-os-pi"), ("flow-os-wasm", "Flow OS ในเบราว์เซอร์", GIF["flow-os-wasm"], ORG + "flow-os-wasm"), ("board-os-template", "จุดเริ่มสำหรับระบบใหม่ สามแบบ", D + "3-three-ways.jpg", ORG + "board-os-template"), ("thai-stt-esp32", "ถอดเสียงภาษาไทยบน ESP32", GIF["thai-stt-esp32"], "https://github.com/laris-co/thai-stt-esp32"),
 ("net-boot-pi", "Bootloader ที่โหลดระบบผ่านเครือข่าย", S + "net-boot-pi.jpg", ALL + "bare-metal/net-boot-pi"), ("ระบบที่ net-boot-pi โหลดมา", "ลูกเจี๊ยบขึ้นจอ แปลว่าโหลดครบและเริ่มได้", S + "net-boot-hello.jpg", ALL + "bare-metal/net-boot-pi"), ("cat-lab-wifi-stick", "จอ VNC ผ่าน Wi-Fi USB หรือสาย LAN", S + "cat-lab-wifi-stick.jpg", ALL + "bare-metal/cat-lab-wifi-stick"), ("wasi-pi", "รัน WebAssembly โดยไม่มี Linux", S + "wasi-pi.jpg", ALL + "bare-metal/wasi-pi"),
 ("hatcher-os", "ข้อความ MQTT โดยไม่มี Linux", S + "hatcher-os.jpg", ALL + "bare-metal/hatcher-os"), ("voice-pi", "กดปุ่ม พูด แล้วข้อความขึ้นจอ", S + "voice-pi.jpg", ALL + "bare-metal/voice-pi"), ("browser-linux", "เบราว์เซอร์ให้ AI agent ใช้", S + "browser-linux.jpg", ALL + "small-linux/browser-linux"), ("claw-pi", "พูดกับบอร์ด แล้ว AI ตอบ ไม่มี Linux", S + "claw-pi.jpg", ALL + "bare-metal/claw-pi"), ("claw-openwrt และ openwrt-gpu", "งานเดียวกันบน OpenWrt ชิปกราฟิกวาดลูกกลม (ภาพวาดตอนออกแบบ)", D + "4-talk-to-the-pi.jpg", ALL + "small-linux")]
HELP = [(1, "ลองบน Raspberry Pi 3 ตัวจริง"), (2, "อ่านหลักสูตรแล้วบอกจุดที่ไม่เข้าใจ"), (3, "ตรวจและปรับบทเรียน"), (5, "Network: driver ของ adapter จริง"), (6, "ลอง USB keyboard และ hub ของจริง"), (4, "ต่อเติม OS v4")]

def slug(c): return f"{int(c['n']):02d}-" + re.sub(r"[^\w]+", "-", c["name"]).strip("-").lower()
def size(f):  # width and height out of a PNG or a JPEG: the page keeps their place before they are loaded, so a jump in the menu lands where it should
    if f.startswith("http"): return ""
    d = open(f, "rb").read()
    if d[:4] == b"\x89PNG": w, h = int.from_bytes(d[16:20], "big"), int.from_bytes(d[20:24], "big")
    else:
        i = 2
        while not (0xC0 <= d[i + 1] <= 0xC3): i += 2 + int.from_bytes(d[i + 2:i + 4], "big")
        h, w = int.from_bytes(d[i + 5:i + 7], "big"), int.from_bytes(d[i + 7:i + 9], "big")
    return f' width="{w}" height="{h}"'
def zoom(big, small, words): return f'<a class="zoom" href="{e(big)}"><img src="{e(small)}"{size(small)} loading="lazy" alt="{e(words)}"></a>'
def course():
    out = []
    for p in loops:
        out.append(f'  <div class="loop" id="loop-{p["n"]}"><h3>Loop {p["n"]}: {e(p["name"])}</h3><p>{e(p["end"])}</p>{zoom(f"{L}loop-{p["n"]}.png", f"course/pictures/loop-{p["n"]}-strip.jpg", f"Loop {p["n"]} {p["name"]}")}')
        for c in p["chapters"]:
            k = slug(c); name = f"บทที่ {c['n']} {c['name']}"; P = "course/pictures/"
            pics = zoom(f"{L}{k}.png", f"{P}{k}-strip.jpg", name) + "".join(zoom(f"{P}{k}-{f}.png", f"{P}{k}-{f}.png", f"{name}: {w}") for f, w in (("1-overview", "ผัง"), ("2-code", "โค้ด")) if os.path.exists(f"{P}{k}-{f}.png"))
            out.append(f'  <article class="chapter"><div><h4><a href="{REPO}/blob/main/course/{k}.md">{e(c["n"])}. {e(c["name"])}</a></h4><p>{e(", ".join(t[2] for t in c["topics"]))}</p></div><div class="pics">{pics}</div></article>')
        out.append("  </div>")
    return "\n".join(out)
def deep(n): return {"Egg OS": "egg-os", "ระบบที่ net-boot-pi โหลดมา": "net-boot-pi"}.get(n, n.split(" ")[0])
def card(n, w, i, src): return f'<div{" class=\'whole\'" if n == "Egg OS" else ""}>{zoom(i, i, n)}<h4><a href="p/{deep(n)}.html">{e(n)}</a></h4><p>{e(w)}</p>' + f'<p class="src"><a href="p/{deep(n)}.html">ดูขั้นตอน</a> · <a href="{e(src)}">Source code</a></p></div>'
rows = re.findall(r"\{ ((?:0x[0-9A-F]{2}(?:, )?){8}) \}", open("programs/font.h").read()); assert len(rows) == 95
font = {chr(32 + i): [int(v, 16) for v in r.split(", ")] for i, r in enumerate(rows) if re.match(r"[A-Z0-9:? ]", chr(32 + i))}
moments = [dict(zip(("time", "title", "text", "img", "kind", "link", "more", "big"), ("2026-" + m[0], *m[1:]))) for m in MOMENTS]
fill = {"REPO": REPO, "COURSE": course(), "SYSTEMS": "\n".join(card(*s) for s in SYSTEMS), "HELP": "".join(f'<li><a href="{REPO}/issues/{n}">{e(w)}</a></li>' for n, w in HELP), "PLAIN": "".join(f"<li>{m[0]} {e(m[1])}: {e(m[2])}</li>" for m in MOMENTS), "MOMENTS": json.dumps(moments, ensure_ascii=False).replace("</", "<\\/"), "FONT": json.dumps(font, separators=(",", ":")), "NOW": moments[-1]["time"], "DOTS": "".join(f'<a href="#loop-{p["n"]}"><span>Loop {p["n"]}: {e(p["name"])}</span></a>' for p in loops),
        "DRAWN": "".join(f"<div>{zoom(b, i, w)}<h4>{e(w)}</h4></div>" for w, i, b in (("Flow OS", D + "1-flow-os.jpg", D + "1-flow-os.jpg"), ("First light", D + "2-first-light.jpg", D + "2-first-light.jpg"), ("พูดกับบอร์ด", D + "4-talk-to-the-pi.jpg", D + "4-talk-to-the-pi.jpg"), ("Bootloader 13 ขั้น", D + "5-bootloader.jpg", L + "bootloader.png"), ("20 บท", "pictures/chapters.jpg", "pictures/chapters.jpg")))}
# ---- a page of its own for each system (its part of STORY.md), and three that answer what people ask: p/NAME.html
def inline(t):                                                  # the little Markdown that STORY.md uses
    t = e(t, quote=False); t = re.sub(r"`([^`]+)`", r"<code>\1</code>", t); t = re.sub(r"\*\*([^*]+)\*\*", r"<b>\1</b>", t)
    return re.sub(r"\[([^\]]+)\]\(([^)]+)\)", lambda m: f'<a href="{m[2] if m[2].startswith("http") else REPO + "/blob/main/" + m[2]}">{m[1]}</a>', t)
def blocks(md):
    out = []
    for b in re.split(r"\n\s*\n", md.strip()):
        m = re.fullmatch(r"!\[([^\]]*)\]\(([^)]+)\)", b.strip())
        if m: src = m[2] if m[2].startswith("http") else "../" + m[2]; out.append(f'<a href="{e(src)}"><img src="{e(src)}" alt="{e(m[1])}"{size(m[2])}></a>')
        elif re.match(r"1\. ", b): out.append("<h2>ขั้นตอน</h2><ol>" + "".join(f"<li>{inline(l.split('. ', 1)[1])}</li>" for l in b.split("\n")) + "</ol>")
        elif b.startswith("**Source:**"): out.append(f"<h2>Source code</h2><p>{inline(b[len('**Source:**'):].strip())}</p>")
        else: out.append(f"<p>{inline(b)}</p>")
    return out
STATE = {int(n): w.strip() for n, w in re.findall(r"^\| \[(\d+)\. [^\n|]*\|[^|\n]*\|([^|\n]*)\|", open("STORY.md", encoding="utf-8").read(), re.M)}      # the third column of its table: has it run on the real board?
def seen(w): return "ทดสอบในเครื่องจำลองแล้ว ยังไม่ได้ขึ้นบอร์ดจริง" + w[len("ยัง"):] if w.startswith("ยัง") else "ใช้ในเบราว์เซอร์ ไม่ต้องใช้บอร์ด" if w.startswith("ไม่ต้อง") else "ขึ้นบอร์ดจริงแล้ว" + w[len("แล้ว"):] if w.startswith("แล้ว") else w
pages = {}; HOME = "https://nat-build-with-oracle.github.io/egg-os/"
for m in re.finditer(r"\n## (\d+)\. ([^\n]+)\n(.*?)(?=\n## \d+\. |\n<sub>)", open("STORY.md", encoding="utf-8").read(), re.S):
    b = [x for x in re.split(r"\n\s*\n", m[3].strip()) if x.strip()]; words = next(x for x in b if not x.startswith(("!", "1.", "**Source"))); pic = re.search(r"!\[[^\]]*\]\(([^)]+)\)", m[3]); pic = pic[1] if pic else D + "4-talk-to-the-pi.jpg"
    pages["egg-os" if m[2] == "Egg OS" else m[2].split(" ")[0]] = (m[2], re.sub(r"\[([^\]]+)\]\([^)]+\)|`", r"\1", words), f'<p class="seen">{e(seen(STATE[int(m[1])]))}</p>' + "\n".join(blocks(m[3].replace(words, "", 1))), pic)
B = REPO + "/blob/main/programs/"
def row(what, does, files, said): return f"<tr><td><b>{what}</b><br>{does}</td><td>{' '.join(f'<a href=&quot;{B}{f}&quot;>{f}</a>'.replace('&quot;', chr(34)) for f in files)}</td><td><code>{e(said)}</code></td></tr>"
pages["kernel"] = ("kernel, memory, scheduler, driver และ file system อยู่ตรงไหน", "โค้ดจริงของแต่ละส่วน กับผลที่ได้ตอนรันในเครื่องจำลอง เขียนเองตั้งแต่คำสั่งแรก ไม่มี Linux ไม่มี Circle",
  "<table><tr><th>ส่วน</th><th>โค้ด</th><th>ผลตอนรัน</th></tr>" + row("Kernel", "เริ่มที่ 0x80000 ลงจาก EL2 ไป EL1 รับ system call จาก EL0", ["start.S", "17-syscall.c"], "hello from EL0 / class 24 at 00080000") + row("Memory manager", "จัดสรร page 4 KB, page table, MMU, cache", ["mmu.h", "16-mmu.c"], "mmu 1 cache 1 / page 801000 same / 0x403010 is 801010: 12345678 / class 25 at 00404000") + row("Scheduler", "timer interrupt สลับสอง task ที่ไม่ยอมหยุดเอง", ["15-scheduler.c", "vectors.inc"], "BBBBBAAAAAABBBBBBAAAAAA...") + row("Driver", "UART, framebuffer, SD card, USB keyboard", ["pi.h", "screen.h", "sd.h", "19-usb.c"], "class 3 keyboard, came: 'hello usb'") + row("File system", "FAT32 อ่านและเขียน ไฟล์อยู่หลังปิดเครื่อง", ["fat.h", "10-files.c"], "after power off and on: ['kept on the card'], fsck says clean") + row("รวมเป็นตัวเดียว", "OS v4: shell กับนาฬิกาพร้อมกัน รันโปรแกรมใน EL0 และหยุดตัวที่แตะ kernel", ["21-egg.c"], "stopped: it touched the kernel, class 24 at 00080000") + "</table>"
  "<h2>รันดูเอง</h2><pre><code>git clone " + REPO + "\ncd egg-os\njust prove</code></pre><p>คำสั่งเดียว build ทุกโปรแกรม เปิดในเครื่องจำลอง แล้วตรวจว่าได้ผลตามตาราง ถ้าไม่ตรงจะขึ้น WRONG GitHub รันคำสั่งเดียวกันนี้ทุกครั้งที่โค้ดเปลี่ยน <a href=\"" + REPO + "/actions\">ดูผลย้อนหลัง</a></p>"
  "<h2>ที่ยังไม่มี</h2><ul><li>โปรแกรมในตารางนี้ยังเห็นในเครื่องจำลองเท่านั้น ยกเว้นส่วนของจอที่โปรแกรมที่ 5 กับ 7 ใช้ ซึ่งเริ่มบนบอร์ดจริงแล้วเมื่อ 31 ธันวาคม</li><li>ภาษาไทย, directory ย่อย, USB และ network ยังเป็นโปรแกรมแยกจาก OS v4</li></ul>", "pictures/os-v2.png")
pages["start"] = ("เริ่มจากศูนย์ ยังไม่ต้องมีบอร์ด", "kernel ตัวแรกมีคำสั่งเดียว ขนาด 4 byte รันในเครื่องจำลองบน Mac หรือ Linux ได้เลย",
  "<h2>1. เตรียมเครื่อง</h2><pre><code># Mac\nbrew install qemu llvm lld just\n# Ubuntu, Debian\nsudo apt install qemu-system-arm clang lld llvm dosfstools mtools just</code></pre><h2>2. รันตัวแรก</h2><pre><code>git clone " + REPO + "\ncd egg-os\njust prove 1     # kernel 1 คำสั่ง\njust screen 7    # shell บนจอ พิมพ์ help ใน Terminal</code></pre><h2>3. อ่านบทแรก แล้วลองแก้</h2><p><a href=\"" + REPO + "/blob/main/course/01-kernel.md\">บทที่ 1 Kernel</a> มีจุดให้ลองแก้และบอกว่าจะเกิดอะไรขึ้น ทำต่อได้ถึง<a href=\"" + REPO + "/tree/main/course\">บทที่ 19</a></p>"
  "<h2>ถ้ามีบอร์ด</h2><p>ใช้ Raspberry Pi 3 A+, 3 B หรือ 3 B+ กับ SD card ที่ไม่มีข้อมูลสำคัญ รัน <code>just card 5</code> จะได้ไฟล์ครบสำหรับการ์ด โปรแกรมนี้แสดงตัวอักษรเต็มจอโดยไม่ต้องต่อสายอื่น ส่วน <code>just card 7</code> ต้องมีสาย USB-UART 3.3 V จึงจะพิมพ์ได้</p><p>โปรแกรมที่ 5 กับ 7 เริ่มบน 3 A+ แล้วโดยโหลดผ่านสาย LAN แต่ยังไม่มีใครลองจาก SD card ถ้าคุณลอง บอกเราด้วยว่าเห็นอะไร</p>", "course/pictures/01-kernel-1-overview.png")
pages["credits"] = ("อะไรของเรา อะไรของคนอื่น", "แยกให้ดูตรง ๆ ว่าส่วนไหนเขียนใหม่ ส่วนไหนใช้ของคนอื่น และใครเป็นคนเขียน",
  "<table><tr><th>งาน</th><th>ของคนอื่นที่ใช้</th><th>ที่เขียนใหม่</th></tr><tr><td><b>Egg OS</b></td><td>font 8x8 (public domain), ตัวอักษรไทยใน <a href=\"https://github.com/nat-build-with-oracle/egg-os/blob/main/programs/thai-font.h\">thai-font.h</a> ดัดแปลงจาก IBM Plex Sans Thai Looped (SIL OFL 1.1) กับ firmware ของ Raspberry Pi ที่บอร์ดต้องมี</td><td>ทุกอย่างที่เหลือ ตั้งแต่คำสั่งแรก</td></tr><tr><td><b>Bootloader</b> ในรูปที่โพสต์</td><td><a href=\"https://github.com/rsta2/circle\">Circle</a> ของ R. Stange เป็นฐาน, FatFs, Monocypher, wpa_supplicant ไดรเวอร์ Wi-Fi USB ดัดแปลงจาก OpenBSD</td><td>ขั้นตอนโหลดระบบ ตรวจ SHA-256 กับลายเซ็น ส่งต่อให้ระบบ และ patch ของ Circle</td></tr><tr><td><b>ระบบบน OpenWrt</b></td><td>OpenWrt, Linux, Mesa, thClaws, herdr</td><td>โปรแกรมจอ เสียง และการคุมทั้งหมด</td></tr></table>"
  "<h2>ใครเขียน</h2><p>โค้ดและบทเรียนเขียนโดย AI ชื่อ Hatcher ทำงานกับ Nat Weerawan ซึ่งเป็นคนกำหนดว่าจะทำอะไร และทดสอบกับบอร์ดจริง</p><h2>License</h2><p>Egg OS เป็น MIT ยกเว้นไฟล์ตัวอักษรไทย programs/thai-font.h ที่เป็น SIL Open Font License 1.1 ระบบที่ใช้ Circle เป็น GPL-3.0 รายชื่อเต็มอยู่ใน <a href=\"" + ALL + "bare-metal/net-boot-pi/LICENCES.md\">LICENCES.md</a> ของแต่ละระบบ ถ้าเจอส่วนไหนที่ยังไม่ได้ให้เครดิต บอกเราได้เลย เราแก้ให้</p>", D + "3-three-ways.jpg")
frame = open("site/page.html", encoding="utf-8").read(); names = list(pages); written = {}
for i, (n, (title, what, body, pic)) in enumerate(pages.items()):
    nxt = names[(i + 1) % len(names)]; t = frame
    for k, v in {"TITLE": e(title), "WHAT": e(what), "SHARE": e(pic if pic.startswith("http") else HOME + pic), "BODY": ("" if "<img" in body else f'<img src="{"" if pic.startswith("http") else "../"}{e(pic)}" alt="{e(title)}"{size(pic)}>') + body, "NEXT": nxt + ".html", "NEXTNAME": "ถัดไป: " + e(pages[nxt][0]), "REPO": REPO}.items(): t = t.replace(f"@@{k}@@", v)
    assert "@@" not in t; written[f"p/{n}.html"] = t.replace('"../site/site.css"', f'"../site/site.css?{zlib.crc32(open("site/site.css", "rb").read()):08x}"')

text = open("site/template.html", encoding="utf-8").read()
for k, v in fill.items(): text = text.replace(f"@@{k}@@", v)
assert "@@" not in text
for f in ("site/site.css", "site/site.js"):          # a browser keeps files for ten minutes. A new version gets a new address, so page and style always belong together
    text = text.replace(f'"{f}"', f'"{f}?{zlib.crc32(open(f, "rb").read()):08x}"')
for f in set(re.findall(r'(?:src|href)="((?:pictures|course|site)/[^"]+)"', text)) | {m[k] for m in moments for k in ("img", "big") if m.get(k, "http")[:4] != "http"}: assert os.path.exists(f.split("?")[0]), f
for rule in re.findall(r"[^{}]+\{[^{}]*overflow(?:-[xy])?: (?:auto|scroll)[^{}]*\}", open("site/site.css").read()): assert "scrollbar-" in rule, "a box that scrolls has to say how its scrollbar looks, else it gets the one of the page: " + rule.strip()[:80]
written["index.html"] = text; old = [f for f, t in written.items() if not os.path.exists(f) or open(f, encoding="utf-8").read() != t]
if "--check" in sys.argv: print("\n".join(f"{f} is old: run tools/site.py" for f in old) or "site: ok"); sys.exit(bool(old))
os.makedirs("p", exist_ok=True)
for f, t in written.items(): open(f, "w", encoding="utf-8").write(t)
print("index.html:", len(text) // 1024, "KB,", len(moments), "moments,", len(pages), "pages in p/:", " ".join(pages))
