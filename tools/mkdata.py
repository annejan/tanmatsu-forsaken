#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
"""Make the folder that the 1998 engine reads from the unpacked ForsakenEX.kpf of Forsaken Remastered.

    python3 -I tools/mkdata.py <unpacked kpf> <new folder>

tools/mkcard.py does this and the two steps after it.

All names become lower case. Textures become FTX1 files under the .png names that the engine asks for: 8 bits a
pixel, 256 colours, at most 256x256 (host/render.c reads them). Sprite lists become .off files. What Remastered does
not have (fonts, a few sprites) is drawn here. The result is the owner's game data: never commit or publish it.
"""
import os, re, shutil, struct, sys
from PIL import Image, ImageDraw, ImageFont

SRC, OUT = sys.argv[1], sys.argv[2]
data = os.path.join(OUT, "data")
made, notes = {}, []


def put(path, blob):
    path = os.path.join(data, path)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(blob)
    kind = path.rsplit(".", 1)[-1]
    n, s = made.get(kind, (0, 0))
    made[kind] = (n + 1, s + len(blob))


def pot(v):
    p = 8
    while p < v and p < 256:
        p *= 2
    return p


def ftx(im):
    if "transparency" in im.info or im.mode in ("RGBA", "LA"):
        im = im.convert("RGBA")
        black = Image.new("RGBA", im.size, (0, 0, 0, 255))
        im = Image.alpha_composite(black, im)
    im = im if im.mode == "P" else im.convert("RGB")
    size = (pot(im.width), pot(im.height))
    if size != im.size:
        im = im.convert("RGB").resize(size, Image.BOX if im.width > size[0] else Image.BILINEAR)
    if im.mode != "P":
        im = im.quantize(256, dither=Image.NONE)
    pal = (im.getpalette("RGB") + [0] * 768)[:768]
    px = im.tobytes()
    holes = {i for i in range(256) if pal[3 * i:3 * i + 3] == [0, 0, 0]}
    share = sum(px.count(bytes([i])) for i in holes) / len(px)
    return b"FTX1" + struct.pack("<HHB3x", im.width, im.height, share > 0.003) + bytes(pal) + px


def off(page, boxes):
    """boxes: (u1, v1, u2, v2, w, h, xoff, yoff); one frame for each"""
    b = struct.pack("<h", 1) + page.encode() + b"\0" + struct.pack("<h", len(boxes))
    for u1, v1, u2, v2, w, h, _, _ in boxes:
        b += struct.pack("<hxxffffhh", 0, u1, v1, u2, v2, w, h)
    b += struct.pack("<h", len(boxes)) + b"".join(struct.pack("<hh", i, 1) for i in range(len(boxes)))
    b += struct.pack("<h", len(boxes)) + b"".join(struct.pack("<hhH", x[6], x[7], i) for i, x in enumerate(boxes))
    return b


def font(name, glyphs, cell, sizes=None, above=False):
    """One page of 16 x n cells with a fixed-width font of this PC, frame i = glyphs[i]; above: the engine gives the lower edge"""
    rows = (len(glyphs) + 15) // 16
    page = Image.new("RGB", (16 * cell, max(pot(rows * cell), rows * cell)), 0)
    try:
        f = ImageFont.truetype("DejaVuSansMono-Bold.ttf", cell - 1)  # Pillow looks here and in the system's font folders
    except OSError:
        sys.exit("The menus' letters need the font DejaVu Sans Mono Bold: install the DejaVu fonts, or put DejaVuSansMono-Bold.ttf in this folder.")
    d, boxes = ImageDraw.Draw(page), []
    for i, g in enumerate(glyphs):
        x, y = i % 16 * cell, i // 16 * cell
        if g == "\0":
            d.rectangle((x, y, x + cell - 2, y + cell - 2), fill=(255, 255, 255))
        elif g != " ":
            d.text((x + cell // 2, y + cell // 2), g, fill=(255, 255, 255), font=f, anchor="mm")
        w, h = sizes(i) if sizes else (cell, cell)
        boxes.append((x / page.width, y / page.height, (x + cell) / page.width, (y + cell) / page.height, w, h, 0, -h if above else 0))
    put(f"textures/{name}.png", ftx(page))
    put(f"offsets/{name}.off", off(name + ".bmp", boxes))


# --- Everything that keeps its form ---
for base, _, files in os.walk(SRC):
    rel = os.path.relpath(base, SRC).replace(os.sep, "/").lower()
    top = rel.split("/")[0]
    if top not in ("levels", "models", "bgobjects", "sounds", "textures"):
        continue
    for n in files:
        src, low = os.path.join(base, n), n.lower()
        dst = rel.replace("sounds", "sound", 1) + "/" + low
        stem, ext = os.path.splitext(dst)
        if ext in (".bmp", ".png", ".tga"):
            if ext == ".png" and os.path.exists(os.path.join(data, stem + ".png")):
                continue
            try:
                put(stem + ".png", ftx(Image.open(src)))
            except Exception as e:
                notes.append(f"{dst}: {e}")
        else:
            with open(src, "rb") as f:
                put(dst, f.read())

# --- Sprites: packed on few pages, for the engine holds at most 50 textures at a time (tload.h MAXTPAGESPERTLOAD) ---
sheets, have = [], {}
names = os.listdir(os.path.join(SRC, "sprites"))
for n in sorted(names):
    if not n.lower().endswith("_sprite.txt"):
        continue
    t = open(os.path.join(SRC, "sprites", n), errors="replace").read()
    m = re.search(r'texture\s+"([^"]+)"', t)
    page = next(p for p in names if p.lower() == os.path.basename(m[1]).lower())
    name = n[:-11].lower()
    have[name] = [tuple(map(int, v)) for v in re.findall(r"sprite\s+\d+\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+)", t)]
    sheets.append((name, Image.open(os.path.join(SRC, "sprites", page)).convert("RGBA")))
need = """Credits Num2 Num3 arc bits expl flare laser pulsar puls_exp pultrail shrapnel smlexpl Trojax1 Trojax2 Troj_exp
Circle Blood Lensflar Afterbrn Grvtrail Soltrail Newtrail Pikgen Scttrail Greyflar BigFlash Splat SpltDrib Target Orb
Solid Multiple Thermo Nmebuits Bigexp1 Mushroom Bubble Nmegen Restart BlueSprk Tentacle Flag Flags chars1 chars2""".split()
dot = Image.new("RGB", (64, 64), 0)
for r in range(31, 0, -1):
    ImageDraw.Draw(dot).ellipse((32 - r, 32 - r, 32 + r, 32 + r), fill=(255 - 8 * r,) * 3)
for n in need:
    if n.lower() in have:
        continue
    notes.append(f"sprite {n}: not in Remastered, a grey dot is used")
    im = Image.new("RGB", (32, 32), (255,) * 3) if n == "Solid" else dot.resize((32, 32))
    have[n.lower()] = [(1, 1, 30, 30)] * 64
    sheets.append((n.lower(), im.convert("RGBA")))
sheets = [s for s in sheets if s[0] in {n.lower() for n in need}]
pages, spot = [], {}  # shelves on pages of 256 x 256; a page: image, y, height of the shelf, x
for name, im in sorted(sheets, key=lambda s: -min(s[1].height, 256)):
    f = min(1, 256 / im.width, 256 / im.height)
    small = im.resize((max(1, int(im.width * f)), max(1, int(im.height * f))), Image.BOX) if f < 1 else im
    w, h = small.size
    for p in pages:
        if p[3] + w > 256 and p[1] + p[2] + h <= 256:
            p[1], p[2], p[3] = p[1] + p[2], 0, 0
        if p[3] + w <= 256 and p[1] + h <= 256 and (h <= p[2] or p[3] == 0):
            break
    else:
        p = [Image.new("RGBA", (256, 256), (0, 0, 0, 255)), 0, 0, 0]
        pages.append(p)
    p[0].alpha_composite(small, (p[3], p[1]))
    spot[name] = (pages.index(p), p[3], p[1], w / im.width, h / im.height)
    p[2], p[3] = max(p[2], h), p[3] + w
for i, p in enumerate(pages):
    put(f"textures/sprites{i}.png", ftx(p[0]))
for name, (i, x0, y0, fx, fy) in spot.items():
    put(f"offsets/{name}.off", off(f"sprites{i}.bmp", [((x0 + x * fx) / 256, (y0 + y * fy) / 256, (x0 + (x + w) * fx) / 256,
        (y0 + (y + h) * fy) / 256, w, h, -(w // 2), -(h // 2)) for x, y, w, h in have[name]]))
for name, page in sheets:  # the ring of an explosion (models/shockwave.mx) asks for this page by its name
    if name == "mushroom" and not os.path.exists(os.path.join(data, "textures/mushroom.png")):
        put("textures/mushroom.png", ftx(page))
notes.append(f"{len(spot)} sprite lists on {len(pages)} pages")


# --- Fonts: text.c InitFont() and title.c InitTextLookup() give the order ---
g = list(" 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.") + [" "] * 90
for at, s in ((73, ",;[]*/+-='"), (86, "?!\"#$%&:@\\<>{}^_`~")):
    g[at:at + len(s)] = s
font("font512", g[:112], 8)
t = [" "] * 74
t[0] = "\0"
for c in range(33, 123):
    i = c - 32 if c < 38 else c - 34 if 40 <= c < 44 else c - 35 if 45 <= c < 91 else c - 67 if c >= 97 else 0
    if i:
        t[i] = chr(c)
t[70:74] = "<>^v"
# large, medium and small letters; the last ones are the spaces
sizes = [(13, 16), (10, 13), (7, 10)]
font("f512x384", t * 3 + [" "] * 34, 16, lambda i: sizes[i // 74] if i < 222 else (7, 10), above=True)

# --- Lists of levels ---
info = open(os.path.join(SRC, "defs/mapInfo.txt"), errors="replace").read()
for kind, out in (("SP", "mission.dat"), ("MP", "battle.dat")):
    names = [n.lower() for n in re.findall(kind + r'_Level[^\n]*filename\s+"([^"]+)"', info)]
    put("levels/" + out, ("\n".join(names) + "\n").encode())
for d in ("configs", "pilots", "scripts", "logs", "savegame", "savegame/screenshots"):
    os.makedirs(os.path.join(OUT, d), exist_ok=True)

for k, (n, s) in sorted(made.items(), key=lambda x: -x[1][1])[:14]:
    print(f"{k:5} {n:5} files {s:10}")
print("\n".join(notes))
