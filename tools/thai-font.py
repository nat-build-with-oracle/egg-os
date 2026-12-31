#!/usr/bin/env python3
"""thai-font.py [FONT.otf]  writes programs/thai-font.h: cells of 10 x 22 pixels for ASCII and Thai
The shapes come from IBM Plex Sans Thai Looped Regular (https://github.com/IBM/plex), SIL Open Font License 1.1.
That licence reserves the name "Plex", so the bitmap made here, a changed version, is called "Egg Thai Bitmap".
Needs Pillow and fontTools (pip install pillow fonttools). The result is committed: nobody needs them to build."""
import os, sys
from PIL import Image, ImageChops, ImageDraw
from fontTools.pens.basePen import BasePen
from fontTools.pens.boundsPen import BoundsPen
from fontTools.ttLib import TTFont

W, H = 10, 22               # one cell
BASE = 18                   # letters stand on row 17: the line lies above row 18
BODY = 9                    # a Thai consonant is 9 rows high, rows 9 to 17
FINE = 16                   # every pixel is first drawn as 16 x 16 points

# Marks are 2 to 4 pixels high. Scaled by the computer they lose their shape, so they are drawn here by hand,
# after the shapes of the font. They end at column 8. Tones use rows 0-2, upper vowels rows 4-7, lower ones rows 19-21.
MARKS = {
    0x0E31: (4, "##...# #.#..# ###.## .####."), 0x0E34: (4, "..##.. .#..#. #....# ######"), 0x0E35: (4, ".....# .##### #....# ######"),
    0x0E36: (4, "...### .###.# #..### ######"), 0x0E37: (4, "...#.# .##### #....# ######"), 0x0E47: (4, "....## ###### #.#.## ######"),
    0x0E4D: (4, ".##. #..# #..# .##."),         0x0E4E: (4, ".### .##. ##.. ###."),
    0x0E48: (0, "## ## ##"),                    0x0E49: (0, "##..# ##### ####."),          0x0E4A: (0, "####.# #.#.## ##.##."),
    0x0E4B: (0, ".#. ### .#."),                 0x0E4C: (0, "...## ####. ###.."),
    0x0E38: (19, "### #.# ..#"),                0x0E39: (19, "###..# #.#..# ..####"),      0x0E3A: (19, "## ##"),
}
UNKNOWN = "######## #......# #..##..# #.#..#.# #....#.# #...#..# #..#...# #......# #..#...# #......# ########"   # U+FFFD

class Flat(BasePen):                                    # the outline of a glyph as polygons
    def __init__(self, glyphs): super().__init__(glyphs); self.all = []; self.now = []
    def _moveTo(self, p): self.now = [p]
    def _lineTo(self, p): self.now.append(p)
    def _curveToOne(self, a, b, c):
        p = self.now[-1]
        for i in range(1, 13):
            t = i / 12; u = 1 - t
            self.now.append(tuple(u*u*u*p[k] + 3*u*u*t*a[k] + 3*u*t*t*b[k] + t*t*t*c[k] for k in (0, 1)))
    def _closePath(self): self.all.append(self.now); self.now = []
    _endPath = _closePath

def draw(font, name):                                   # one glyph in one cell: 22 numbers, bit 0 is the left column
    glyphs = font.getGlyphSet(); box = BoundsPen(glyphs); glyphs[name].draw(box)
    if not box.bounds: return [0] * H
    x0, _, x1, _ = box.bounds
    wide = max(1, min(9, round((x1 - x0) / 68)))        # wide letters are pressed into 9 columns
    left = (W - wide) // 2
    x = lambda v: left + (v - x0) * wide / (x1 - x0)
    y = lambda v: BASE - (v * BODY / 550 if v >= 0 else v * 4 / 295)    # the deepest letters still end inside the cell
    outline = Flat(glyphs); glyphs[name].draw(outline); ink = Image.new("1", (W * FINE, H * FINE))
    for points in outline.all:
        one = Image.new("1", ink.size); ImageDraw.Draw(one).polygon([(x(a) * FINE, y(b) * FINE) for a, b in points], fill=1)
        ink = ImageChops.logical_xor(ink, one)          # a polygon inside another one makes the hole
    part = ink.convert("L").resize((W, H), Image.BOX)   # how much of each pixel is inside
    for enough in (0.42, 0.3, 0.15):                    # a thin line such as "-" may need a lower limit
        rows = [sum(1 << i for i in range(W) if part.getpixel((i, j)) >= enough * 255) for j in range(H)]
        if any(rows): return rows
    sys.exit(f"{name}: nothing is left of it")

def pattern(top, text, right):                          # hand drawn rows, placed so that they end at column "right"
    rows = [0] * H; lines = text.split()
    for j, line in enumerate(lines): rows[top + j] = sum(1 << (right - len(line) + 1 + i) for i, c in enumerate(line) if c == "#")
    return rows

def main():
    path = sys.argv[1] if len(sys.argv) > 1 else os.path.expanduser("~/Library/Fonts/IBMPlexSansThaiLooped-Regular.otf")
    font = TTFont(path); names = font.getBestCmap()
    cells, labels = [], []
    def add(rows, label): cells.append(rows); labels.append(label)
    for c in range(32, 127): add(draw(font, names[c]), f"U+{c:04X} " + ("backslash" if c == 92 else chr(c)))     # a comment may not end in one
    for c in range(0x0E01, 0x0E5C):
        if c in MARKS: add(pattern(*MARKS[c], 8), f"U+{c:04X} {chr(c)}")
        elif c in names: add(draw(font, names[c]), f"U+{c:04X} {chr(c)}")
        else: add([0] * H, f"U+{c:04X} is not a character")
    for c, form in ((0x0E0D, "less"), (0x0E10, "less"), (0x0E0E, "short"), (0x0E0F, "short")):      # for a vowel below
        add(draw(font, f"uni{c:04X}.{form}"), f"U+{c:04X} {chr(c)} .{form}")
    add(pattern(7, UNKNOWN, 8), "U+FFFD")

    # tall consonants: how far the marks above have to move to the left, so that they end before the tall stroke
    left = [0] * 0x5B
    for c in (0x0E1B, 0x0E1D, 0x0E1F, 0x0E2C):
        above = cells[95 + c - 0x0E01][4:BODY - 1]
        left[c - 0x0E01] = min(3, W - min(i for i in range(W) for r in above if r >> i & 1))

    # ฐ ศ ส ฮ have a small tail up to row 8, right under the marks: the tail goes one pixel right, the marks two left
    for c in (0x0E10, 0x0E28, 0x0E2A, 0x0E2E):
        tail = cells[95 + c - 0x0E01]
        tail[BODY - 1] <<= 1
        left[c - 0x0E01] = 2

    note = font["name"].getDebugName(0)
    out = f"""// thai-font.h: made by tools/thai-font.py, do not edit. "Egg Thai Bitmap", cells of {W} x {H} pixels.
// Changed from IBM Plex Sans Thai Looped Regular: scaled to these cells, the marks drawn again by hand.
// {note}
// Copyright (c) 2017 IBM Corp. with Reserved Font Name "Plex".
// This file is Font Software under the SIL Open Font License, Version 1.1 (not under the MIT License of the code).
// The licence: thai-font-LICENSE.txt, beside this file.
enum {{ CELL_W = {W}, CELL_H = {H}, THAI = 95, THAI_FORMS = 95 + 0x5B, UNKNOWN = 95 + 0x5B + 4 }};

static const u8 thai_left[0x5B] = {{ {", ".join(map(str, left))} }};     // U+0E01 to U+0E5B

static const u16 thai_font[{len(cells)}][{H}] = {{
"""
    out += "".join("    {" + ",".join(f"0x{v:03x}" for v in rows) + "},  // " + label + "\n" for rows, label in zip(cells, labels)) + "};\n"
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "programs", "thai-font.h"), "w", encoding="utf-8") as f: f.write(out)
    print(f"{len(cells)} cells, marks move left: " + " ".join(f"{chr(0x0E01 + i)} {v}" for i, v in enumerate(left) if v))

main()
