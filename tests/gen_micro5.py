#!/usr/bin/env python3
"""Gera src/hudfont.c: os dígitos 0-9 da fonte Micro 5 (Google Fonts, SIL OFL 1.1) na grade nativa de pixels (3x5).

Uso:  npm pack @fontsource/micro-5 && tar xzf fontsource-micro-5-*.tgz
      python3 tests/gen_micro5.py package/files/micro-5-latin-400-normal.woff > src/hudfont.c
Requer fonttools e pillow. O contorno da fonte usa uma grade de 150 unidades (upem 1650), ou seja, 11 px de em = 1 pixel por unidade da grade."""
import sys, io
from fontTools.ttLib import TTFont
from PIL import ImageFont

font = TTFont(sys.argv[1]); font.flavor = None
buf = io.BytesIO(); font.save(buf); buf.seek(0)
pil = ImageFont.truetype(buf, 11)
rows, widths = [], []
for ch in "0123456789":
    m = pil.getmask(ch, mode="1")
    w, h = m.size
    assert h == 5, (ch, h)
    px = [[1 if m.getpixel((x, y)) else 0 for x in range(w)] for y in range(h)]
    gw = max(x for r in px for x, v in enumerate(r) if v) + 1          # largura útil (o '1' tem 2; os outros, 3)
    assert gw <= 3
    rows.append([sum(v << (2 - x) for x, v in enumerate(r[:3])) for r in px]); widths.append(gw)
print("/* Gerado por tests/gen_micro5.py. Dígitos da fonte Micro 5 (Google Fonts, SIL Open Font License 1.1; ver assets/Micro5-OFL.txt). */")
print('#include "hudfont.h"\n')
print("const unsigned char HUDFONT_ROWS[10][5] = {      /* bit 2 = pixel da esquerda, bit 0 = da direita */")
for ch, r in zip("0123456789", rows): print("    { %s },   /* %s */" % (", ".join("0x%X" % v for v in r), ch))
print("};")
print("const unsigned char HUDFONT_W[10] = { %s };" % ", ".join(map(str, widths)))
