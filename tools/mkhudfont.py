#!/usr/bin/env python3
# tools/mkhudfont.py FONT.ttf PIXELS > lib/r3d_hud_font.h
# The HUD's font: printable ASCII and the degree sign, each glyph an 8-bit
# coverage bitmap in a fixed cell (the font is monospaced). Made from
# DejaVu Sans Mono Bold (Bitstream Vera licence: third/dejavu/LICENSE).
# Copyright (c) 2026 Andrew Youll. MIT licence (see LICENSE).
import sys
from PIL import Image, ImageDraw, ImageFont

path, px = sys.argv[1], int(sys.argv[2])
font = ImageFont.truetype(path, px)
chars = [chr(c) for c in range(32, 127)] + ["°"]
asc, desc = font.getmetrics()
cw = max(int(round(font.getlength(c))) for c in chars)
ch = asc + desc
out = []
for c in chars:
    im = Image.new("L", (cw, ch), 0)
    ImageDraw.Draw(im).text((0, 0), c, font=font, fill=255)
    out.append(im.tobytes())

print("/* r3d_hud_font.h: made by tools/mkhudfont.py from %s at %d px.\n"
      "   Glyphs 32-126, then the degree sign; each R3D_HUD_FW x R3D_HUD_FH\n"
      "   bytes of coverage, top row first. DejaVu fonts: Bitstream Vera\n"
      "   licence (third/dejavu/LICENSE). */" % (path.split("/")[-1], px))
print("#define R3D_HUD_FW %d" % cw)
print("#define R3D_HUD_FH %d" % ch)
print("#define R3D_HUD_FN %d" % len(chars))
print("static const unsigned char r3d_hud_font[R3D_HUD_FN][R3D_HUD_FH * R3D_HUD_FW] = {")
for c, b in zip(chars, out):
    print("  { /* %s */" % ("degree" if c == "°" else repr(c).replace("*/", "* /")))
    for r in range(ch):
        print("    " + ",".join("%d" % v for v in b[r * cw:(r + 1) * cw]) + ",")
    print("  },")
print("};")
