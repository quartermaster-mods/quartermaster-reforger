#!/usr/bin/env python3
"""Add ARSENAL in place of WEAPONS to the QM decal (QM_Locker_decal_*.png, made by locker_decal.py).

The QM arsenal is the vanilla wooden weapon crate (EquipmentBoxWooden_Weapon_01.xob), which shows the WEAPONS word of
the same decal atlas; the QM locker shows EQUIPMENT. One decal serves both boxes. Same method as locker_decal.py:
the vanilla stencil glyphs are cut with mask, colour and roughness together, no scaling (ARSENAL has as many letters
as WEAPONS and is narrower).

Run inside ref/locker-decal/ (vanilla atlas PNGs, see locker_decal.py) after locker_decal.py:
  reads 1_Maske_Buchstabenform.png, 2_Farbe.png, 3_Rauheit_NICHT_AENDERN.png (glyph sources)
  and QM_Locker_decal_A.png, QM_Locker_decal_BCR.png (QUARTERMASTER already in), writes them back with ARSENAL.
"""
from PIL import Image, ImageChops

mask = Image.open("1_Maske_Buchstabenform.png").convert("L")
colour = Image.open("2_Farbe.png").convert("RGB")
rough = Image.open("3_Rauheit_NICHT_AENDERN.png").convert("L")
out_mask = Image.open("QM_Locker_decal_A.png").convert("L")
bcr = Image.open("QM_Locker_decal_BCR.png").convert("RGBA")
out_colour = bcr.convert("RGB")
out_rough = bcr.getchannel("A")

ROW_TOP = {"LAUNCHERS": 650, "WEAPONS": 818}
# Columns measured from the mask (stencil letters are two pieces; the range holds both)
GLYPHS = {
    "A": ("WEAPONS", 200, 226),
    "R": ("LAUNCHERS", 325, 349),
    "S": ("WEAPONS", 324, 349),
    "E": ("WEAPONS", 173, 195),
    "N": ("WEAPONS", 293, 317),
    "L": ("LAUNCHERS", 110, 129),
}
WORD = ["A", "R", "S", "E", "N", "A", "L"]
TOP = 818                     # letter top of WEAPONS, kept
CENTRE_X = (129 + 349) // 2   # centre of WEAPONS
GAP = 6
CUT_ABOVE, CUT_BELOW = 4, 9
CLEAR = (110, 805, 370, 880)  # WEAPONS wiped in the mask

pieces = []
for name in WORD:
    row, x0, x1 = GLYPHS[name]
    top = ROW_TOP[row]
    box = (x0, top - CUT_ABOVE, x1 + 1, top + 49 + CUT_BELOW)
    pieces.append([img.crop(box) for img in (mask, colour, rough)])

width = sum(p[0].width for p in pieces) + GAP * (len(pieces) - 1)
left = CENTRE_X - width // 2
print(f"ARSENAL: {width} px wide, x {left}..{left + width - 1} (WEAPONS was 129..349)")

out_mask.paste(0, CLEAR)
# Colour and roughness under the old word: plain background from the text-free band above WEAPONS (y 760..800)
band = (CLEAR[0], 760, CLEAR[2], 800)
for img in (out_colour, out_rough):
    y = CLEAR[1]
    while y < CLEAR[3]:
        h = min(band[3] - band[1], CLEAR[3] - y)
        img.paste(img.crop((band[0], band[1], band[2], band[1] + h)), (CLEAR[0], y))
        y += h

x = left
for m, c, r in pieces:
    pos = (x, TOP - CUT_ABOVE)
    region = out_mask.crop((pos[0], pos[1], pos[0] + m.width, pos[1] + m.height))
    out_mask.paste(ImageChops.lighter(region, m), pos)
    out_colour.paste(c, pos, m)
    out_rough.paste(r, pos, m)
    x += m.width + GAP

out_mask.save("QM_Locker_decal_A.png")
result = out_colour.convert("RGBA")
result.putalpha(out_rough)
result.save("QM_Locker_decal_BCR.png")

region = (0, 600, 512, 1000)
preview = Image.new("RGB", (region[2] - region[0], region[3] - region[1]), (52, 58, 40))
preview.paste(out_colour.crop(region), (0, 0), out_mask.crop(region))
preview.save("preview_arsenal.png")
print("written: QM_Locker_decal_A.png, QM_Locker_decal_BCR.png (QUARTERMASTER and ARSENAL), preview_arsenal.png")
