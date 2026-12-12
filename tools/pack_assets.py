#!/usr/bin/env python3
"""
pack_assets.py - build BALATRO.PAK for the PS2 runtime.

Reads the *unmodified* Balatro DS port project (the folder you unzipped) and
packs everything the game needs at runtime into ONE file:

  * index.lua and src/*.lua           (kind 0, raw bytes)
  * every sprites/**/*.png            (kind 1 = 8-bit palette + indices,
                                       kind 2 = raw RGBA when > 256 colours)
  * a generated 6x11 bitmap font      ("ps2/font6x11.png", kind 1)

One file means one open() on the USB/OPL device instead of ~560 small ones.
The original project is never modified and nothing from it is copied anywhere
except into the .pak you build locally.

Usage:  python3 tools/pack_assets.py <Balatro-DS-Port-main> <out/BALATRO.PAK>
Needs:  Python 3 + Pillow
"""
import os
import struct
import sys

from PIL import Image, ImageDraw, ImageFont

MAGIC = b"BPK1"
KIND_RAW, KIND_PAL, KIND_RGBA = 0, 1, 2
# name[56] offset size w h kind pad ncolors
ENTRY = struct.Struct("<56sIIHHBBH")
FONT_NAME = "ps2/font6x11.png"
FONT_CELL_W, FONT_CELL_H, FONT_COLS, FONT_ROWS = 6, 11, 16, 6   # ASCII 32..127


def font_atlas():
    """White 6x11 glyphs for ASCII 32..127 on transparent (tinted at draw time)."""
    f = ImageFont.load_default_imagefont()
    img = Image.new("RGBA", (FONT_CELL_W * FONT_COLS, FONT_CELL_H * FONT_ROWS), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    for i in range(FONT_COLS * FONT_ROWS):
        ch = chr(32 + i)
        if i >= 95:          # 127 and up: leave blank
            continue
        x, y = (i % FONT_COLS) * FONT_CELL_W, (i // FONT_COLS) * FONT_CELL_H
        d.text((x, y), ch, font=f, fill=(255, 255, 255, 255))
    return img


def encode_image(img):
    """-> (kind, ncolors, payload)"""
    img = img.convert("RGBA")
    w, h = img.size
    raw = img.tobytes()
    data = []
    for i in range(0, len(raw), 4):
        p = (raw[i], raw[i + 1], raw[i + 2], raw[i + 3])
        data.append((0, 0, 0, 0) if p[3] == 0 else p)
    colors = []
    lookup = {}
    for p in data:
        if p not in lookup:
            if len(lookup) >= 256:
                # too many colours for a palette: keep exact RGBA
                return KIND_RGBA, 0, b"".join(bytes(p) for p in data)
            lookup[p] = len(colors)
            colors.append(p)
    pal = b"".join(bytes(c) for c in colors)
    idx = bytes(lookup[p] for p in data)
    return KIND_PAL, len(colors), pal + idx


def music_layers(src):
    """The DS soundbank (Maxmod) -> 5 raw signed 8-bit loops. ncolors holds the playback rate."""
    path = os.path.join(src, "soundbanks", "soundbank.bin")
    if not os.path.isfile(path):
        print("note: no soundbanks/soundbank.bin, the PS2 build will be silent")
        return []
    d = open(path, "rb").read()
    ns, _ = struct.unpack_from("<HH", d, 0)
    if d[4:12] != b"*maxmod*":
        raise SystemExit("soundbank.bin is not a maxmod bank")
    out = []
    for i in range(ns):
        p = struct.unpack_from("<I", d, 12 + 4 * i)[0]
        size = struct.unpack_from("<I", d, p)[0]
        freq = struct.unpack_from("<H", d, p + 8 + 10)[0]
        n = size - 16 - 4
        data = d[p + 24:p + 24 + n]
        out.append(("music/layer%d.s8" % i, KIND_RAW, 0, 0, freq * 32, data))
    return out


def collect(src):
    items = []  # (name, kind, w, h, ncolors, payload)
    for rel in ["index.lua"] + sorted("src/" + f for f in os.listdir(os.path.join(src, "src")) if f.endswith(".lua")):
        with open(os.path.join(src, rel), "rb") as fh:
            items.append((rel, KIND_RAW, 0, 0, 0, fh.read()))
    for root, _, files in os.walk(os.path.join(src, "sprites")):
        for f in sorted(files):
            if not f.lower().endswith(".png"):
                continue
            full = os.path.join(root, f)
            rel = os.path.relpath(full, src).replace(os.sep, "/")
            im = Image.open(full)
            kind, nc, payload = encode_image(im)
            items.append((rel, kind, im.width, im.height, nc, payload))
    here = os.path.dirname(os.path.abspath(__file__))
    with open(os.path.join(here, "..", "lua", "ps2_prelude.lua"), "rb") as fh:
        items.append(("ps2/prelude.lua", KIND_RAW, 0, 0, 0, fh.read()))
    items.extend(music_layers(src))
    fa = font_atlas()
    kind, nc, payload = encode_image(fa)
    items.append((FONT_NAME, kind, fa.width, fa.height, nc, payload))
    return items


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    src, out = sys.argv[1], sys.argv[2]
    if not os.path.isfile(os.path.join(src, "index.lua")):
        print("error: %s does not look like the Balatro DS port folder (no index.lua)" % src)
        return 1
    items = collect(src)
    items.sort(key=lambda it: it[0].encode())
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    with open(out, "wb") as fh:
        fh.write(MAGIC + struct.pack("<II", len(items), 0))   # table offset patched below
        table = []
        for name, kind, w, h, nc, payload in items:
            while fh.tell() % 4:
                fh.write(b"\0")
            off = fh.tell()
            fh.write(payload)
            nb = name.encode()
            if len(nb) > 55:
                raise SystemExit("name too long: " + name)
            table.append(ENTRY.pack(nb, off, len(payload), w, h, kind, 0, nc))
        while fh.tell() % 4:
            fh.write(b"\0")
        toff = fh.tell()
        for t in table:
            fh.write(t)
        fh.seek(8)
        fh.write(struct.pack("<I", toff))
    kinds = {0: 0, 1: 0, 2: 0}
    for it in items:
        kinds[it[1]] += 1
    size = os.path.getsize(out)
    print("wrote %s: %d entries (%d scripts, %d paletted images, %d RGBA images), %.1f KB"
          % (out, len(items), kinds[0], kinds[1], kinds[2], size / 1024.0))
    return 0


if __name__ == "__main__":
    sys.exit(main())
