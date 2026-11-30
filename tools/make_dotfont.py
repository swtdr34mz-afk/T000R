# Makes src/ui/DotFont.h: a 5 x 7 dot font for the scoreboard display (ASCII 32..95), traced from DejaVu Sans Mono Bold.
import numpy as np, sys
from PIL import Image, ImageDraw, ImageFont
f = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf", 200)
rows = []
for c in range(32, 96):
    ch = chr(c)
    im = Image.new("L", (130, 200), 0)
    d = ImageDraw.Draw(im)
    # cap height region: from top of 'H' to baseline
    d.text((5, -38), ch, font=f, fill=255)
    a = np.array(im, np.float32) / 255
    # the 5 x 7 cells over the cap height box (x 8..118, y 0..147)
    box = a[2:149, 8:118]
    cell = np.zeros((7, 5))
    for y in range(7):
        for x in range(5):
            cell[y, x] = box[y*21:(y+1)*21, x*22:(x+1)*22].mean()
    bits = (cell > 0.33).astype(int)
    rows.append([int("".join(map(str, r)), 2) for r in bits])
out = ["/* SPDX-License-Identifier: MPL-2.0 */", "/* a 5 x 7 dot font (ASCII 32..95), made by tools/make_dotfont.py: 7 rows a glyph, 5 bits each (MSB left) */",
       "#pragma once", "#include <cstdint>", "namespace trui", "{", "static const uint8_t DOTFONT[64][7] = {"]
for i, r in enumerate(rows):
    out.append("    {" + ", ".join(f"0x{v:02x}" for v in r) + "},  /* " + repr(chr(32+i)) + " */")
out += ["};", "} // namespace trui", ""]
open(sys.argv[1], "w").write("\n".join(out))
# a proof sheet
sheet = Image.new("L", (64*8, 12), 0)
px = sheet.load()
for i, r in enumerate(rows):
    for y in range(7):
        for x in range(5):
            if r[y] >> (4-x) & 1: px[i*8+x+1, y+2] = 255
sheet.resize((64*8*4, 48), Image.NEAREST).save("/tmp/dotfont.png")
