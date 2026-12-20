"""The letters of the drawn screen (source/ui.c, RRC_PACK_UI), made from the font "M PLUS Rounded 1c" (Copyright 2016 The Rounded M+ Project Authors,
SIL Open Font License 1.1: OFL.txt next to this file; it has no reserved font name):

    python make_font.py <folder with MPLUSRounded1c-ExtraBold.ttf and MPLUSRounded1c-Bold.ttf> [ui_font.bin]

The two files are in https://github.com/google/fonts, folder ofl/mplusrounded1c. Needs Pillow.

ui_font.bin, big-endian: 'RUIF', u16 version (1), u16 number of faces, u16 first character, u16 number of characters, u32 0; then for each face
u16 line height, u16 0, u32 where its glyphs are; a glyph is u32 where its picture is, u8 width, u8 height, s8 left (from the pen), s8 top (above the
baseline), u16 advance in 64ths of a pixel, u16 0. A picture has 4 bits a pixel (how much of it the letter covers), a row begins with a whole byte.
Every face is there twice: for a 4:3 screen, and right after it a quarter narrower, for a console set to 16:9, whose picture the TV makes wider again."""
import math
import os
import struct
import sys

from PIL import Image, ImageFont

FIRST, LAST = 0x20, 0x7E
FACES = [("ExtraBold", 25), ("ExtraBold", 21), ("Bold", 17), ("Bold", 14)]  # enum face in source/ui.c: title, row, body, small
K = 8  # drawn this much bigger, then averaged


def glyph(font, char, squeeze):
    advance = font.getlength(char) / K * squeeze
    left, top, right, bottom = font.getbbox(char, anchor="ls")  # relative to the pen on the baseline, downwards
    if right <= left or bottom <= top:
        return None, 0, 0, 0, 0, advance
    x0, x1 = math.floor(left * squeeze / K), math.ceil(right * squeeze / K)
    y0, y1 = math.floor(top / K), math.ceil(bottom / K)
    w, h = x1 - x0, y1 - y0
    # the letter on a big sheet whose corner is a whole pixel of the result; for 16:9 the sheet's pixels stand for less
    sheet = Image.new("L", (round(w * K / squeeze) + 1, h * K), 0)
    from PIL import ImageDraw
    ImageDraw.Draw(sheet).text((-x0 * K / squeeze, -y0 * K), char, font=font, fill=255, anchor="ls")
    small = sheet.resize((w, h), Image.BOX, box=(0, 0, w * K / squeeze, h * K))
    return small, w, h, x0, -y0, advance


def main():
    folder = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "ui_font.bin")
    faces, pictures = [], bytearray()
    for weight, size in FACES:
        font = ImageFont.truetype(os.path.join(folder, "MPLUSRounded1c-%s.ttf" % weight), size * K, layout_engine=ImageFont.Layout.BASIC)
        for squeeze in (1.0, 0.75):
            table = []
            for code in range(FIRST, LAST + 1):
                picture, w, h, left, top, advance = glyph(font, chr(code), squeeze)
                at = len(pictures)
                if picture is not None:
                    data = picture.load()
                    for y in range(h):
                        row = [min(15, round((data[x, y] / 255) ** 0.88 * 15)) for x in range(w)]  # a touch stronger: light letters on a dark screen
                        if w & 1:
                            row.append(0)
                        pictures += bytes(row[i] << 4 | row[i + 1] for i in range(0, len(row), 2))
                table.append((at, w, h, left, top, round(advance * 64)))
            faces.append((round(size * 1.35), table))
    head = 16 + 8 * len(faces)
    glyphs_at = head
    pictures_at = head + sum(12 * len(t) for _, t in faces)
    blob = bytearray(struct.pack(">4sHHHHI", b"RUIF", 1, len(faces), FIRST, LAST - FIRST + 1, 0))
    for height, table in faces:
        blob += struct.pack(">HHI", height, 0, glyphs_at)
        glyphs_at += 12 * len(table)
    for _, table in faces:
        for at, w, h, left, top, advance in table:
            blob += struct.pack(">IBBbbHH", pictures_at + at, w, h, left, top, advance, 0)
    assert len(blob) == pictures_at
    blob += pictures
    open(out, "wb").write(blob)
    print("%s: %d faces, %d bytes" % (out, len(faces), len(blob)))


main()
