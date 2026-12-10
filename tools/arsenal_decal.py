#!/usr/bin/env python3
"""Write QUARTERMASTER / ARSENAL in place of WEAPONS on the QM decal (QM_Locker_decal_*.png from locker_decal.py).

The QM arsenal is the vanilla wooden weapon crate (EquipmentBoxWooden_Weapon_01.xob, decal slot
EquipmentBoxWooden_Weapon_01_Decal), which shows the WEAPONS part of the same atlas on its lid; the QM locker shows
EQUIPMENT. One decal serves both boxes. Measured with a grid texture in Workbench (10 December 2026): the lid shows
about x 112..365, y 786..876 of the atlas. Two lines, centred: QUARTERMASTER (scaled to fit the width) over ARSENAL
(larger). Glyphs are the vanilla stencil letters, cut with mask, colour and roughness together, scaled evenly.

Run inside ref/locker-decal/ (vanilla atlas PNGs, see locker_decal.py) right after locker_decal.py: it reads
QM_Locker_decal_A.png and QM_Locker_decal_BCR.png (QUARTERMASTER on the locker part) and writes them back.
"""
from PIL import Image, ImageChops

mask = Image.open("1_Maske_Buchstabenform.png").convert("L")
colour = Image.open("2_Farbe.png").convert("RGB")
rough = Image.open("3_Rauheit_NICHT_AENDERN.png").convert("L")
out_mask = Image.open("QM_Locker_decal_A.png").convert("L")
bcr = Image.open("QM_Locker_decal_BCR.png").convert("RGBA")
out_colour = bcr.convert("RGB")
out_rough = bcr.getchannel("A")

ROW_TOP = {"EQUIPMENT": 62, "LAUNCHERS": 650, "WEAPONS": 818}
# Columns measured from the mask (stencil letters are two pieces; the range holds both)
GLYPHS = {
    "Q": ("EQUIPMENT", 152, 177),
    "U": ("EQUIPMENT", 185, 209),
    "T": ("EQUIPMENT", 368, 391),
    "M": ("EQUIPMENT", 263, 299),
    "E": ("WEAPONS", 173, 195),
    "A": ("WEAPONS", 200, 226),
    "R": ("LAUNCHERS", 325, 349),
    "S": ("WEAPONS", 324, 349),
    "N": ("WEAPONS", 293, 317),
    "L": ("LAUNCHERS", 110, 129),
}
GAP = 6
CUT_ABOVE, CUT_BELOW = 4, 9
WINDOW = (112, 786, 365, 876)          # what the lid shows
CENTRE_X = (WINDOW[0] + WINDOW[2]) // 2
MARGIN = 10                            # kept free inside the window on the left and right
LINES = [("QUARTERMASTER", 794, None), ("ARSENAL", 831, 36)]   # word, letter top, letter height (None: fit width)
CLEAR = (96, 770, 384, 892)            # WEAPONS and the window wiped (LAUNCHERS ends at 707, AMMUNITION starts at 926)
BAND = (96, 712, 384, 762)             # text-free background used to paint over the old word


def word_pieces(word, scale):
    pieces = []
    for letter in word:
        row, x0, x1 = GLYPHS[letter]
        top = ROW_TOP[row]
        box = (x0, top - CUT_ABOVE, x1 + 1, top + 49 + CUT_BELOW)
        size = (max(1, round((box[2] - box[0]) * scale)), max(1, round((box[3] - box[1]) * scale)))
        pieces.append([img.crop(box).resize(size, Image.LANCZOS) for img in (mask, colour, rough)])
    return pieces


out_mask.paste(0, CLEAR)
for img in (out_colour, out_rough):
    y = CLEAR[1]
    while y < CLEAR[3]:
        h = min(BAND[3] - BAND[1], CLEAR[3] - y)
        img.paste(img.crop((BAND[0], BAND[1], BAND[2], BAND[1] + h)), (CLEAR[0], y))
        y += h

for word, top, height in LINES:
    natural = sum(GLYPHS[c][2] - GLYPHS[c][1] + 1 for c in word) + GAP * (len(word) - 1)
    room = WINDOW[2] - WINDOW[0] - 2 * MARGIN
    scale = room / natural if height is None else height / 49
    scale = min(scale, room / natural)
    pieces = word_pieces(word, scale)
    gap = round(GAP * scale)
    width = sum(p[0].width for p in pieces) + gap * (len(pieces) - 1)
    x = CENTRE_X - width // 2
    print(f"{word}: scale {scale:.2f}, letters {49 * scale:.0f} px, x {x}..{x + width - 1}, y {top}..{top + round(49 * scale)}")
    for m, c, r in pieces:
        pos = (x, top - round(CUT_ABOVE * scale))
        region = out_mask.crop((pos[0], pos[1], pos[0] + m.width, pos[1] + m.height))
        out_mask.paste(ImageChops.lighter(region, m), pos)
        out_colour.paste(c, pos, m)
        out_rough.paste(r, pos, m)
        x += m.width + gap

out_mask.save("QM_Locker_decal_A.png")
result = out_colour.convert("RGBA")
result.putalpha(out_rough)
result.save("QM_Locker_decal_BCR.png")

preview = Image.new("RGB", (WINDOW[2] - WINDOW[0], WINDOW[3] - WINDOW[1]), (52, 58, 40))
preview.paste(out_colour.crop(WINDOW), (0, 0), out_mask.crop(WINDOW))
preview.resize((preview.width * 3, preview.height * 3), Image.LANCZOS).save("preview_arsenal.png")
print("written: QM_Locker_decal_A.png, QM_Locker_decal_BCR.png, preview_arsenal.png (the lid's window, 3x)")
