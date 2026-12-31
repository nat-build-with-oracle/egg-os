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
]
SYSTEMS = [ # name, what, picture, source
 ("Egg OS", "เริ่มจากคำสั่งแรก ไม่มี Linux ไม่มี library", "pictures/os-v2.png", REPO),
 ("rpi-vnc-boot", "จอ VNC บน Raspberry Pi OS", GIF["rpi-vnc-boot"], ORG + "rpi-vnc-boot"), ("rpi-vnc-openwrt", "จอ VNC บน OpenWrt ขนาด 13 MB", GIF["rpi-vnc-openwrt"], ORG + "rpi-vnc-openwrt"), ("rpi-vnc-baremetal", "จอ VNC แบบไม่มี Linux", GIF["rpi-vnc-baremetal"], ORG + "rpi-vnc-baremetal"),
 ("flow-os-pi", "พูด แล้วเห็นเป็นข้อความภาษาไทย", GIF["flow-os-pi"], ORG + "flow-os-pi"), ("flow-os-wasm", "Flow OS ในเบราว์เซอร์", GIF["flow-os-wasm"], ORG + "flow-os-wasm"), ("board-os-template", "จุดเริ่มสำหรับระบบใหม่ สามแบบ", D + "3-three-ways.jpg", ORG + "board-os-template"), ("thai-stt-esp32", "ถอดเสียงภาษาไทยบน ESP32", GIF["thai-stt-esp32"], "https://github.com/laris-co/thai-stt-esp32"),
 ("net-boot-pi", "Bootloader ที่โหลดระบบผ่านเครือข่าย", S + "net-boot-pi.jpg", ALL + "bare-metal/net-boot-pi"), ("ระบบที่ net-boot-pi โหลดมา", "ลูกเจี๊ยบขึ้นจอ แปลว่าโหลดครบและเริ่มได้", S + "net-boot-hello.jpg", ALL + "bare-metal/net-boot-pi"), ("cat-lab-wifi-stick", "จอ VNC ผ่าน Wi-Fi USB หรือสาย LAN", S + "cat-lab-wifi-stick.jpg", ALL + "bare-metal/cat-lab-wifi-stick"), ("wasi-pi", "รัน WebAssembly โดยไม่มี Linux", S + "wasi-pi.jpg", ALL + "bare-metal/wasi-pi"),
 ("hatcher-os", "ข้อความ MQTT โดยไม่มี Linux", S + "hatcher-os.jpg", ALL + "bare-metal/hatcher-os"), ("voice-pi", "กดปุ่ม พูด แล้วข้อความขึ้นจอ", S + "voice-pi.jpg", ALL + "bare-metal/voice-pi"), ("browser-linux", "เบราว์เซอร์ให้ AI agent ใช้", S + "browser-linux.jpg", ALL + "small-linux/browser-linux"), ("claw-pi", "พูดกับบอร์ด แล้ว AI ตอบ ไม่มี Linux", S + "claw-pi.jpg", ALL + "bare-metal/claw-pi"), ("claw-openwrt และ openwrt-gpu", "งานเดียวกันบน OpenWrt ชิปกราฟิกวาดลูกกลม (ภาพวาดตอนออกแบบ)", D + "4-talk-to-the-pi.jpg", ALL + "small-linux")]
HELP = [(1, "ลองบน Raspberry Pi 3 ตัวจริง"), (2, "อ่านหลักสูตรแล้วบอกจุดที่ไม่เข้าใจ"), (3, "ตรวจและปรับบทเรียน"), (4, "รวมทุกส่วนเป็น OS ตัวเดียว"), (5, "Network: USB LAN adapter, DHCP, TCP"), (6, "USB keyboard ของจริง"), (7, "FAT32: ชื่อไฟล์ยาว, directory ย่อย"), (8, "ภาษาไทยบนจอ")]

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
def card(n, w, i, src): return f'<div{" class=\'whole\'" if n == "Egg OS" else ""}>{zoom(i, i, n)}<h4>{e(n)}</h4><p>{e(w)}</p>' + f'<p class="src"><a href="{e(src)}">Source code</a></p></div>'
rows = re.findall(r"\{ ((?:0x[0-9A-F]{2}(?:, )?){8}) \}", open("programs/font.h").read()); assert len(rows) == 95
font = {chr(32 + i): [int(v, 16) for v in r.split(", ")] for i, r in enumerate(rows) if re.match(r"[A-Z0-9:? ]", chr(32 + i))}
moments = [dict(zip(("time", "title", "text", "img", "kind", "link", "more", "big"), ("2026-" + m[0], *m[1:]))) for m in MOMENTS]
fill = {"REPO": REPO, "COURSE": course(), "SYSTEMS": "\n".join(card(*s) for s in SYSTEMS), "HELP": "".join(f'<li><a href="{REPO}/issues/{n}">{e(w)}</a></li>' for n, w in HELP), "PLAIN": "".join(f"<li>{m[0]} {e(m[1])}: {e(m[2])}</li>" for m in MOMENTS), "MOMENTS": json.dumps(moments, ensure_ascii=False).replace("</", "<\\/"), "FONT": json.dumps(font, separators=(",", ":")), "NOW": moments[-1]["time"], "DOTS": "".join(f'<a href="#loop-{p["n"]}"><span>Loop {p["n"]}: {e(p["name"])}</span></a>' for p in loops),
        "DRAWN": "".join(f"<div>{zoom(b, i, w)}<h4>{e(w)}</h4></div>" for w, i, b in (("Flow OS", D + "1-flow-os.jpg", D + "1-flow-os.jpg"), ("First light", D + "2-first-light.jpg", D + "2-first-light.jpg"), ("พูดกับบอร์ด", D + "4-talk-to-the-pi.jpg", D + "4-talk-to-the-pi.jpg"), ("Bootloader 13 ขั้น", D + "5-bootloader.jpg", L + "bootloader.png"), ("20 บท", "pictures/chapters.jpg", "pictures/chapters.jpg")))}
text = open("site/template.html", encoding="utf-8").read()
for k, v in fill.items(): text = text.replace(f"@@{k}@@", v)
assert "@@" not in text
for f in ("site/site.css", "site/site.js"):          # a browser keeps files for ten minutes. A new version gets a new address, so page and style always belong together
    text = text.replace(f'"{f}"', f'"{f}?{zlib.crc32(open(f, "rb").read()):08x}"')
for f in set(re.findall(r'(?:src|href)="((?:pictures|course|site)/[^"]+)"', text)) | {m[k] for m in moments for k in ("img", "big") if m.get(k, "http")[:4] != "http"}: assert os.path.exists(f.split("?")[0]), f
for rule in re.findall(r"[^{}]+\{[^{}]*overflow(?:-[xy])?: (?:auto|scroll)[^{}]*\}", open("site/site.css").read()): assert "scrollbar-" in rule, "a box that scrolls has to say how its scrollbar looks, else it gets the one of the page: " + rule.strip()[:80]
if "--check" in sys.argv:
    ok = os.path.exists("index.html") and open("index.html", encoding="utf-8").read() == text; print("site: ok" if ok else "index.html is old: run tools/site.py"); sys.exit(not ok)
open("index.html", "w", encoding="utf-8").write(text); print("index.html:", len(text) // 1024, "KB,", len(set(re.findall(r'<img src="([^"]+)"', text)) | {m["img"] for m in moments}), "pictures,", len(moments), "moments")
