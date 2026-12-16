#!/usr/bin/env python3
"""image_to_header.py – wandelt ein Bild in ein eingebautes Motiv (C-Header) für die Firmware um.

    python3 image_to_header.py tasse.png --name CUP2 --out ../firmware/roxy_epaper/cup2_bitmap.h

- Eingabe: PNG/JPG/… (SVG vorher z. B. mit Inkscape oder rsvg-convert in PNG umwandeln)
- Das Bild wird in --max-w × --max-h eingepasst und per Schwelle in Schwarz/Weiß umgewandelt.
- Ausgabe: 1 Bit pro Pixel, höchstwertiges Bit = linkes Pixel, 1 = schwarz.
Ein Header namens cup2_bitmap.h mit --name CUP2 wird von der Firmware automatisch als
„Tasse 2“ eingebunden. Eigene Motive lassen sich aber auch einfach über die Webseite hochladen.

Benötigt: pip install pillow
"""
import argparse

from PIL import Image

ap = argparse.ArgumentParser()
ap.add_argument("image")
ap.add_argument("--name", default="CUP2", help="Präfix der Symbole, z. B. CUP2 -> CUP2_BITMAP, CUP2_W, CUP2_H")
ap.add_argument("--out", required=True)
ap.add_argument("--max-w", type=int, default=760)
ap.add_argument("--max-h", type=int, default=440)
ap.add_argument("--threshold", type=int, default=160, help="0–255, darunter = schwarz")
ap.add_argument("--invert", action="store_true")
a = ap.parse_args()

im = Image.open(a.image)
if im.mode in ("RGBA", "LA", "P"):
    im = im.convert("RGBA")
    bg = Image.new("RGBA", im.size, (255, 255, 255, 255))
    im = Image.alpha_composite(bg, im)
im = im.convert("L")
scale = min(a.max_w / im.width, a.max_h / im.height)
w, h = max(1, round(im.width * scale)), max(1, round(im.height * scale))
im = im.resize((w, h), Image.LANCZOS)
px = im.load()

data = bytearray(((w + 7) // 8) * h)
for y in range(h):
    for x in range(w):
        black = px[x, y] < a.threshold
        if black != a.invert:
            data[y * ((w + 7) // 8) + x // 8] |= 0x80 >> (x & 7)

with open(a.out, "w") as f:
    f.write(f"// Eingebautes Motiv, {w}x{h} Pixel, 1 Bit (1 = schwarz). Erzeugt mit tools/image_to_header.py\n")
    f.write("#pragma once\n#include <stdint.h>\n\n")
    f.write(f"static const int {a.name}_W = {w}, {a.name}_H = {h};\n")
    f.write(f"static const uint8_t {a.name}_BITMAP[] = {{\n")
    for i in range(0, len(data), 20):
        f.write("  " + ", ".join(f"0x{b:02x}" for b in data[i:i + 20]) + ",\n")
    f.write("};\n")
print(f"{a.out}: {w}x{h} Pixel, {len(data)} Byte")
