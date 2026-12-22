#!/usr/bin/env python3
"""Render every sprite frame in themes.h as a zoomed PNG, to check art without flashing.

Usage:
  python3 tools/preview_sprites.py esp_keychain/themes.h out.png [--w 24] [--h 24]

Requires Pillow: pip install pillow
"""
import argparse
import re

from PIL import Image, ImageDraw


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("themes")
    ap.add_argument("out")
    ap.add_argument("--w", type=int, default=24)
    ap.add_argument("--h", type=int, default=24)
    ap.add_argument("--scale", type=int, default=10)
    a = ap.parse_args()

    src = open(a.themes).read()
    pattern = r"static const uint8_t (\w+)\[\] PROGMEM = \{(.*?)\};"
    frames = [(m.group(1), [int(x, 16) for x in re.findall(r"0x([0-9A-Fa-f]{2})", m.group(2))])
              for m in re.finditer(pattern, src, re.S)]
    bpr = (a.w + 7) // 8
    s, pad, lab = a.scale, 12, 18
    cell_w, cell_h = a.w * s, a.h * s
    out = Image.new("RGB", (len(frames) * (cell_w + pad) + pad, cell_h + lab + 2 * pad), (30, 30, 34))
    d = ImageDraw.Draw(out)
    for i, (name, data) in enumerate(frames):
        x0, y0 = pad + i * (cell_w + pad), pad + lab
        d.text((x0, pad), name.replace("sprite_", ""), fill=(220, 220, 220))
        d.rectangle([x0, y0, x0 + cell_w - 1, y0 + cell_h - 1], fill=(5, 5, 12))
        for row in range(a.h):
            for col in range(a.w):
                idx = row * bpr + col // 8
                if idx < len(data) and data[idx] & (1 << (col & 7)):
                    d.rectangle([x0 + col * s, y0 + row * s, x0 + col * s + s - 2, y0 + row * s + s - 2],
                                fill=(140, 210, 255))
    out.save(a.out)
    print(f"{len(frames)} frames -> {a.out}")


if __name__ == "__main__":
    main()
