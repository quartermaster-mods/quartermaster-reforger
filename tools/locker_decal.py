#!/usr/bin/env python3
"""Compose QUARTERMASTER from the vanilla stencil glyphs of the decal atlas, in place of EQUIPMENT.

No scaling: every glyph keeps its original pixels (all letters are 49 px high in the atlas), aligned on the letter
top of its source word and spaced like the vanilla words. Mask, colour and roughness are cut together, so wear and
paint match. Output:
  QM_Locker_decal_A.png    mask (L)
  QM_Locker_decal_BCR.png  colour + roughness in alpha (RGBA)
  preview_old.png, preview_new.png

Run inside a work folder (ref/locker-decal/, git-ignored: vanilla textures) that holds the vanilla atlas as PNG:
  1_Maske_Buchstabenform.png    EquipmentBoxWooden_decal_A.edds   (tools/edds2png.py)
  2_Farbe.png                   RGB of EquipmentBoxWooden_decal_BCR.edds
  3_Rauheit_NICHT_AENDERN.png   alpha (roughness) of EquipmentBoxWooden_decal_BCR.edds
then copy the two QM_Locker_decal_*.png to QM_Core/Assets/QM/Locker/Data/ and reimport them in Workbench.
"""
from PIL import Image, ImageChops

mask = Image.open("1_Maske_Buchstabenform.png").convert("L")
colour = Image.open("2_Farbe.png").convert("RGB")
rough = Image.open("3_Rauheit_NICHT_AENDERN.png").convert("L")

# Letter top of each source word (Q's tail and nothing else reaches outside 49 px)
ROW_TOP = {"EQUIPMENT": 62, "LAUNCHERS": 650, "WEAPONS": 818}
# Glyph column ranges, read from the atlas (stencil letters can be two pieces; both are inside the range)
GLYPHS = {
    "Q": ("EQUIPMENT", 152, 177),
    "U": ("EQUIPMENT", 185, 209),
    "T": ("EQUIPMENT", 368, 391),
    "M": ("EQUIPMENT", 263, 299),
    "E1": ("EQUIPMENT", 124, 146),
    "E2": ("LAUNCHERS", 295, 317),
    "A1": ("LAUNCHERS", 134, 160),
    "A2": ("WEAPONS", 200, 226),
    "R": ("LAUNCHERS", 325, 349),
    "S": ("LAUNCHERS", 355, 380),
}
WORD = ["Q", "U", "A1", "R", "T", "E1", "R", "M", "A2", "S", "T", "E2", "R"]

TOP = 62              # letter top of EQUIPMENT, kept
CENTRE_X = 258        # centre of EQUIPMENT (124..393)
GAP = 6               # spacing between letters in the vanilla words
CUT_ABOVE, CUT_BELOW = 4, 9   # rows cut around the 49 px letters (Q's tail is below)
CLEAR = (40, 50, 480, 128)    # area wiped in the mask (old word)

# The model shows only a window of the atlas around EQUIPMENT: in Workbench, letters outside about x 75..442 were cut
# off. The word is scaled down evenly (width and height alike, no squeezing) to fit MAX_WIDTH with a margin.
MAX_WIDTH = 350

natural = sum(GLYPHS[n][2] - GLYPHS[n][1] + 1 for n in WORD) + GAP * (len(WORD) - 1)
scale = min(1.0, MAX_WIDTH / natural)
print(f"natural width {natural} px, scale {scale:.3f} (letters {49 * scale:.1f} px high)")

pieces = []
for name in WORD:
    row, x0, x1 = GLYPHS[name]
    top = ROW_TOP[row]
    box = (x0, top - CUT_ABOVE, x1 + 1, top + 49 + CUT_BELOW)
    size = (round((box[2] - box[0]) * scale), round((box[3] - box[1]) * scale))
    pieces.append([img.crop(box).resize(size, Image.LANCZOS) for img in (mask, colour, rough)])

GAP = round(GAP * scale)
width = sum(p[0].width for p in pieces) + GAP * (len(pieces) - 1)
left = CENTRE_X - width // 2
print(f"QUARTERMASTER: {width} px wide, x {left}..{left + width - 1} (EQUIPMENT was 124..393, MEDICAL EQUIPMENT 11..505)")

out_mask, out_colour, out_rough = mask.copy(), colour.copy(), rough.copy()
out_mask.paste(0, CLEAR)
# Colour and roughness: replace the old word with plain background from the text-free band above it (y 0..49),
# so no old paint shows at letter edges or in the smaller mips
band_h = 50
for img in (out_colour, out_rough):
    y = CLEAR[1]
    while y < CLEAR[3]:
        h = min(band_h, CLEAR[3] - y)
        img.paste(img.crop((CLEAR[0], 0, CLEAR[2], h)), (CLEAR[0], y))
        y += h
x = left
# keep the vertical middle of the old letters (62 + 49 / 2)
glyph_top = round(TOP + 49 / 2 - 49 * scale / 2)
for m, c, r in pieces:
    pos = (x, glyph_top - round(CUT_ABOVE * scale))
    # mask: keep the brighter value, so the margins of a cut never erase a neighbour
    region = out_mask.crop((pos[0], pos[1], pos[0] + m.width, pos[1] + m.height))
    out_mask.paste(ImageChops.lighter(region, m), pos)
    # colour and roughness: only where this glyph is drawn
    out_colour.paste(c, pos, m)
    out_rough.paste(r, pos, m)
    x += m.width + GAP

out_mask.save("QM_Locker_decal_A.png")
bcr = out_colour.convert("RGBA")
bcr.putalpha(out_rough)
bcr.save("QM_Locker_decal_BCR.png")

# Preview: decal over the box's green paint, as on the model (whole upper band of the left half)
for name, (m, c) in {"old": (mask, colour), "new": (out_mask, out_colour)}.items():
    region = (0, 40, 512, 230)
    base = Image.new("RGB", (region[2] - region[0], region[3] - region[1]), (52, 58, 40))
    base.paste(c.crop(region), (0, 0), m.crop(region))
    base.resize((base.width * 2, base.height * 2), Image.LANCZOS).save(f"preview_{name}.png")
print("written: QM_Locker_decal_A.png, QM_Locker_decal_BCR.png, preview_old.png, preview_new.png")
