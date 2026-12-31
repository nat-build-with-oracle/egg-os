// The time machine. The dial is an ordinary strip that scrolls: 24 pixels are one hour, and the hour under the needle is the time
const $ = id => document.getElementById(id), HOUR = 24, MS = 3600e3, at = s => Date.parse(s.replace(" ", "T") + ":00Z");
const start = at("2026-12-26 08:00"), now = at(NOW), later = now + 14 * MS, end = later + 2 * MS;
const calm = matchMedia("(prefers-reduced-motion: reduce)"), dial = $("dial"), track = $("track"), box = document.querySelector(".machine");
const M = [...MOMENTS.map(m => ({ ...m, t: at(m.time) })), { t: later, later: true, title: "วันที่ไข่ฟัก", text: "ระบบก่อนหน้านี้รันบนบอร์ดจริงมาแล้วหลายตัว โหลดผ่านสาย LAN ด้วย bootloader ของเราเอง โปรแกรมที่ 5 กับ 7 ของ Egg OS ขึ้นทางเดียวกันแล้ว ตัวต่อไปคือ OS v4 ที่รวมทุกส่วนหลักไว้ในตัวเดียว", kind: "ยังไม่มีภาพ คุณส่งภาพแรกมาได้", link: "https://github.com/nat-build-with-oracle/egg-os/issues/1", more: "เป็นคนแรกที่ลองบนบอร์ดจริง" }];
const x = t => (t - start) / MS * HOUR, last = M.length - 2;
let current = -1, playing = 0;

track.style.setProperty("--h", HOUR + "px");
function add(cls, left, width, text) { const d = document.createElement("div"); d.className = cls; d.style.left = left + "px"; if (width) d.style.width = width + "px"; if (text) d.textContent = text; track.append(d); return d; }
function lay() { // half the dial lies before the first hour and after the last one, so that the needle reaches both
  const half = dial.clientWidth / 2, keep = current < 0 ? now : time(); track.replaceChildren(); track.style.width = x(end) + 2 * half + "px";
  add("dark", 0, half + x(start - 2 * MS)); // before the story
  for (let d = at("2026-12-26 00:00"); d < end; d += 24 * MS) {
    const a = Math.max(d + 18 * MS, start), b = Math.min(d + 30 * MS, end); if (b > a) add("dark", half + x(a), x(b) - x(a));
  }
  add("hours", half, x(end));
  for (let d = at("2026-12-27 00:00"); d < now; d += 24 * MS) add("date", half + x(d), 0, new Date(d).getUTCDate() + " ธ.ค.");
  M.forEach((m, i) => { const b = document.createElement("button"); b.className = "stop" + (m.later ? " later" : "") + (i === current ? " here" : ""); b.style.left = half + x(m.t) + "px"; b.tabIndex = -1; b.title = m.title; b.setAttribute("aria-hidden", "true"); b.onclick = () => { if (!dragged) { stop(); go(i); } }; m.mark = b; track.append(b); });
  dial.scrollLeft = x(keep);
}
const time = () => start + dial.scrollLeft / HOUR * MS;
function go(i, ms = 700) { // travels there; a long way takes a little longer
  i = Math.max(0, Math.min(M.length - 1, i)); const from = dial.scrollLeft, to = x(M[i].t) + .5, t0 = performance.now(), id = ++trip; target = i;
  if (calm.matches) { dial.scrollLeft = to; return; }
  const long = ms + Math.min(1300, Math.abs(to - from) * .8);
  requestAnimationFrame(function step(t) { if (id !== trip) return; const k = Math.min(1, Math.max(0, (t - t0) / long)), e = k < .5 ? 4 * k ** 3 : 1 - (2 - 2 * k) ** 3 / 2; dial.scrollLeft = from + (to - from) * e; if (k < 1) requestAnimationFrame(step); else target = null; });
}
let trip = 0, target = null, dragged = false;

const pen = $("clock").getContext("2d"), MONTH = ["JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"], two = n => String(n).padStart(2, "0");
function letters(text, row, big, colour) { pen.fillStyle = colour; [...text].forEach((c, k) => FONT[c]?.forEach((bits, y) => { for (let b = 0; b < 8; b++) if (bits >> b & 1) pen.fillRect((k * 8 + b) * big, row + y * big, big, big); })); }
function clock(t) {
  const c = pen.canvas, d = new Date(t), unknown = t > now + MS / 2, colour = getComputedStyle(box).getPropertyValue("--fg"); c.width = 480; c.height = 168;
  const day = unknown ? "?? ???" : `${two(d.getUTCDate())} ${MONTH[d.getUTCMonth()]}`, hour = unknown ? "??:??" : `${two(d.getUTCHours())}:${two(d.getUTCMinutes())}`;
  letters(day, 0, 5, colour); letters(hour, 56, 12, colour); c.setAttribute("aria-label", unknown ? "ยังไม่รู้เวลา" : day + " " + hour);
}
function ago(t) { const h = Math.round((now - t) / MS); return h < 0 ? "หลังจากวันนี้" : h < 1 ? "วันที่เปิดให้ทุกคน" : "ย้อนไปจากวันที่เปิดให้ทุกคน " + (h >= 24 ? `${h / 24 | 0} วัน ` : "") + (h % 24 ? `${h % 24} ชั่วโมง` : ""); }
function show(i) {
  if (i === current) return; M[current]?.mark?.classList.remove("here"); current = i; const m = M[i]; m.mark?.classList.add("here");
  $("title").textContent = m.title; $("text").textContent = m.text; $("more").href = m.link; $("more").textContent = m.more; $("kind").textContent = m.kind;
  const img = $("shown"); img.hidden = !!m.later; $("egg").toggleAttribute("hidden", !m.later); $("glass").disabled = !!m.later; $("glass").classList.toggle("own", !!m.img?.endsWith("os-v2.png"));
  if (!m.later) { img.src = m.img; img.alt = m.title; img.classList.remove("arrive"); void img.offsetWidth; img.classList.add("arrive"); }
  $("back").disabled = !i; $("next").disabled = i === M.length - 1; dial.setAttribute("aria-valuemax", M.length - 1); dial.setAttribute("aria-valuenow", i); dial.setAttribute("aria-valuetext", m.time ? `${m.time.slice(5)} ${m.title}` : m.title);
}
let wait = 0;
function read() { wait = 0; const t = time(), h = new Date(t).getUTCHours(); box.dataset.light = h >= 18 || h < 6 ? "night" : "day"; let i = 0; M.forEach((m, k) => { if (m.t <= t + 60e3) i = k; }); show(i); clock(M[i].t - t < 60e3 && t - M[i].t < 4 * 60e3 ? M[i].t : t); $("ago").textContent = ago(t); }
dial.addEventListener("scroll", () => { wait ||= requestAnimationFrame(read); });

function stop() { clearInterval(playing); playing = 0; $("play").textContent = "เล่นตั้งแต่ต้น"; }
$("play").onclick = () => { if (playing) { stop(); trip++; return; } $("play").textContent = "หยุด"; go(0); playing = setInterval(() => { const i = (target ?? current) + 1; if (i >= M.length) return stop(); go(i); }, 3600); };
const step = by => { stop(); go((target ?? current) + by); };
$("back").onclick = () => step(-1); $("next").onclick = () => step(1);
dial.addEventListener("keydown", e => { const by = { ArrowLeft: -1, ArrowRight: 1, Home: -99, End: 99 }[e.key]; if (by) { e.preventDefault(); step(by); } });
let hold = null; // a mouse drags the strip; fingers and trackpads scroll it by themselves
dial.addEventListener("pointerdown", e => { stop(); trip++; target = null; dragged = false; if (e.pointerType === "mouse") hold = { x: e.clientX, left: dial.scrollLeft }; });
addEventListener("pointermove", e => { if (!hold) return; const by = e.clientX - hold.x; if (Math.abs(by) > 4) { dragged = true; dial.classList.add("held"); } if (dragged) dial.scrollLeft = hold.left - by; });
addEventListener("pointerup", () => { hold = null; dial.classList.remove("held"); });
dial.addEventListener("wheel", () => { stop(); trip++; target = null; }, { passive: true });

// where the reader is: the item in the navbar, the dot at the right
const dots = [...document.querySelectorAll(".dots a")], menu = [...document.querySelectorAll('nav a[href^="#"]')], places = dots.map(a => document.querySelector(a.getAttribute("href"))); let here = -1, aimed = null;
const mark = (list, on) => list.forEach(a => a === on ? a.setAttribute("aria-current", "location") : a.removeAttribute("aria-current"));
function where() {
  let k = 0; places.forEach((p, i) => { if (p.getBoundingClientRect().top <= innerHeight * .3) k = i; }); if (scrollY + innerHeight >= document.documentElement.scrollHeight - 2) k = places.length - 1; if (aimed !== null) k = aimed;
  if (k === here) return; here = k; dots.forEach((a, i) => a.classList.toggle("past", i < k)); mark(dots, dots[k]); const part = "#" + places[k].closest("section").id; mark(menu, menu.find(a => a.getAttribute("href") === part));
  document.querySelectorAll('[data-go="top"], [data-go="-1"]').forEach(b => b.disabled = !k); document.querySelectorAll('[data-go="1"], [data-go="end"]').forEach(b => b.disabled = k === places.length - 1);
}
addEventListener("scroll", where, { passive: true }); addEventListener("scrollend", () => { aimed = null; where(); }); addEventListener("wheel", () => { aimed = null; }, { passive: true }); addEventListener("resize", where); where();
dots.forEach((a, i) => a.addEventListener("click", () => { aimed = i; }));
document.querySelectorAll("[data-go]").forEach(b => b.onclick = () => { const go = b.dataset.go, k = go === "top" ? 0 : go === "end" ? places.length - 1 : here + +go; aimed = k; go === "top" ? scrollTo(0, 0) : go === "end" ? scrollTo(0, document.documentElement.scrollHeight) : places[k].scrollIntoView(); where(); });

// large pictures
const big = $("big"), pan = $("pan"), bigimg = $("bigimg");
function open(src, name) { pan.classList.remove("true"); $("size").textContent = "ขยาย"; bigimg.src = src; bigimg.alt = name; $("bigname").textContent = name; $("raw").href = src; big.showModal(); }
function size() { const on = pan.classList.toggle("true"); $("size").textContent = on ? "ย่อให้พอดีจอ" : "ขยาย"; }
$("size").onclick = size; $("shut").onclick = () => big.close(); big.addEventListener("close", () => bigimg.removeAttribute("src"));
document.addEventListener("click", e => { const a = e.target.closest("a.zoom"); if (a && !e.metaKey && !e.ctrlKey) { e.preventDefault(); open(a.href, a.querySelector("img").alt); } });
$("glass").onclick = () => { const m = M[current]; if (!m.later) { stop(); open(m.big || m.img, m.title); } };
let grab = null;
pan.addEventListener("pointerdown", e => { grab = { x: e.clientX, y: e.clientY, l: pan.scrollLeft, t: pan.scrollTop, moved: false, mouse: e.pointerType === "mouse" }; }); bigimg.draggable = false;
pan.addEventListener("pointermove", e => { if (!grab) return; const a = e.clientX - grab.x, b = e.clientY - grab.y; if (Math.abs(a) + Math.abs(b) > 6) grab.moved = true; if (grab.moved && grab.mouse) { pan.scrollLeft = grab.l - a; pan.scrollTop = grab.t - b; } });
pan.addEventListener("click", e => { const g = grab; grab = null; if (g?.moved || e.target !== bigimg) return; const r = bigimg.getBoundingClientRect(), k = Math.min(r.width / bigimg.naturalWidth, r.height / bigimg.naturalHeight), px = (e.clientX - r.left - (r.width - bigimg.naturalWidth * k) / 2) / k, py = (e.clientY - r.top - (r.height - bigimg.naturalHeight * k) / 2) / k; size(); if (pan.classList.contains("true")) { pan.scrollLeft = px - pan.clientWidth / 2; pan.scrollTop = py - pan.clientHeight / 2; } });
pan.addEventListener("pointerleave", () => { grab = null; });

let width = 0; new ResizeObserver(() => { if (dial.clientWidth !== width) { width = dial.clientWidth; lay(); read(); } }).observe(dial);
