"""The pictures and the sound of the CTGP Classic Launcher's channel, made from CTGP Classic's own graphics, in the sizes that make_art.py explains:
python make_art_classic.py --menus <folder with the pack's Title.szs and Strap.szs> --font <folder with MPLUSRounded1c-ExtraBold.ttf> --out <folder> [--preview]
python make_art_classic.py --sound-only --out <folder>        only sound.wav (the pictures made last time are in classic/)

  bg.png      what lies behind the launcher's screen (packs/classic/make_screen.py): slate with fine lines and a faint ring, the menus' bands with their
              orange line and the checkers in their corners, in a thin frame
  logo.png    the pack's lettering from its boot screen: CTGP Revolution, Classic
  conl.png    LAUNCHER on an orange button, as the chosen entry of the launcher's menu        conr.png   the menus' checkers
  icon1.png   CTGP, Classic in the same lettering on slate        icon2.png   the button and the checkers on slate
  sound.wav   four soft notes going up and a chord (make_art.py's, with other notes: nobody's recording)
--preview also writes preview_banner.png and preview_icons.png, as make_art.py does.
Needs Wiimm's SZS tools (wszst, wimgt) and Pillow. The font is the launcher's (assets/ui_font)."""
import argparse
import os
import sys
import tempfile

from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..", "..", "packs", "classic")]
import make_art  # noqa: E402
import make_screen  # noqa: E402

PANES = make_art.PANES
# where the words are on the boot screen's 608 x 456 picture
FIRST_LINE = (14, 116, 596, 202)  # CTGP Revolution
CTGP = (14, 120, 212, 202)
CLASSIC = (206, 204, 410, 276)
CHOSEN = ((250, 158, 36), (232, 84, 22), (255, 226, 150), (92, 30, 6))  # source/ui.c's chosen entry: top, bottom, rim, the letters' edge
# the sound: D4, F#4, A4, D5, and D major under it
NOTES = [(293.66, 0.00), (369.99, 0.18), (440.00, 0.36), (587.33, 0.54)]
CHORD = [(146.83, 0.80), (293.66, 0.80), (369.99, 0.80), (440.00, 0.80)]


def load_strap(menus, work):
    make_screen.run(os.path.join(make_screen.WIIMM, "wszst.exe"), "extract", os.path.join(menus, "Strap.szs"), "-d", os.path.join(work, "Strap"), "-q", "-o")
    png = os.path.join(work, "strap.png")
    make_screen.run(os.path.join(make_screen.WIIMM, "wimgt.exe"), "decode", os.path.join(work, "Strap", "Textures(NW4R)", "strapA_608x456"), "-d", png, "-q", "-o")
    return Image.open(png).convert("RGB")


def words(strap, box, width):
    """part of the boot screen's silver lettering, its black surroundings to nothing"""
    cut = strap.crop(box)
    grey = cut.convert("L")
    # lighter than on the boot screen's black: this stands on grey
    light = grey.point(lambda v: min(255, round(v * 1.12 + 18)))
    alpha = grey.point(lambda v: 0 if v < 10 else min(255, round((v - 10) * 3.4)))
    out = Image.merge("RGBA", (light, light, light, alpha))
    return out.resize((width, round(cut.height * width / cut.width)), Image.LANCZOS)


def on(size, *parts):
    """pictures, each on its place, put together on nothing, with a soft dark shadow"""
    out = Image.new("RGBA", size, (0, 0, 0, 0))
    for picture, x, y in parts:
        out.alpha_composite(picture, (x if x is not None else (size[0] - picture.width) // 2, y))
    return make_art.shadowed(out, 3, 230)


def button(size, text, font_file, letters):
    """the launcher's lit button: an orange box with a light rim and white letters"""
    k = 4
    w, h = size[0] * k, size[1] * k
    top, bottom, rim, edge = CHOSEN
    shape = Image.new("L", (w, h), 0)
    ImageDraw.Draw(shape).rounded_rectangle((0, 0, w - 1, h - 1), radius=10 * k, fill=255)
    fill = Image.new("RGB", (w, h))
    pen = ImageDraw.Draw(fill)
    for y in range(h):
        t = y / (h - 1)
        colour = [a + (b - a) * t for a, b in zip(top, bottom)]
        if t < 0.48:  # the glossy upper half
            colour = [v + (255 - v) * 0.30 * (1 - t / 0.48 * 0.55) for v in colour]
        pen.line((0, y, w, y), fill=tuple(round(v) for v in colour))
    pen.rounded_rectangle((k, k, w - 1 - k, h - 1 - k), radius=9 * k, outline=rim, width=2 * k)
    font = ImageFont.truetype(font_file, letters * k)
    pen.text((w / 2, h / 2), text, font=font, fill=(255, 255, 255), anchor="mm", stroke_width=round(1.6 * k), stroke_fill=edge)
    pen.text((w / 2, h / 2), text, font=font, fill=(255, 255, 255), anchor="mm")
    out = fill.convert("RGBA")
    out.putalpha(shape)
    return out.resize(size, Image.LANCZOS)


def band_of(textures, name, width, scale):
    """one of the menus' bands (make_screen.band, which has its size from BAND), and its checkers' picture and distance from the right edge"""
    before = make_screen.BAND
    make_screen.BAND = scale
    try:
        band = make_screen.band(textures, name, width)
    finally:
        make_screen.BAND = before
    part = scale / 0.60
    return band, textures["check"].resize((round(132 * part), round(44 * part)), Image.LANCZOS), round(10 * part)


def bands_on(picture, textures, bottom, top=0):
    """the bands across the bottom and (top: its size) the top, with the checkers in their right corners"""
    w, h = picture.size
    band, check, away = band_of(textures, "bottom", w, bottom)
    band = band.transpose(Image.FLIP_TOP_BOTTOM)
    lift = round(18 * bottom / 0.60)  # (make_screen.screen: the band's outer part stays outside)
    picture.alpha_composite(band.crop((0, 0, w, band.height - lift)), (0, h - band.height + lift))
    picture.alpha_composite(check, (w - check.width - away, h - round(check.height * 0.66)))
    if top:
        band, check, away = band_of(textures, "top", w, top)
        picture.alpha_composite(band, (0, 0))
        cream = Image.new("RGBA", check.size, make_screen.CREAM + (255,))
        cream.putalpha(check.getchannel("A"))
        picture.alpha_composite(cream, (w - check.width - away, 0))


def framed(picture, radius, line):
    """a thin light frame with round corners; outside it nothing (the Wii Menu's screen is black there)"""
    w, h = picture.size
    frame = Image.new("L", (w, h), 0)
    ImageDraw.Draw(frame).rounded_rectangle((0, 0, w - 1, h - 1), radius=radius, fill=255)
    picture.putalpha(frame)
    ImageDraw.Draw(picture).rounded_rectangle((line // 2, line // 2, w - 1 - line // 2, h - 1 - line // 2), radius=radius - 1, outline=(206, 206, 212, 255), width=line)
    return picture


def icon_back(textures, size):
    k = 2
    back = make_screen.slate(size[0] * k, size[1] * k, 8).convert("RGBA")
    bands_on(back, textures, 0.20 * k)
    back = back.resize(size, Image.LANCZOS)
    ImageDraw.Draw(back).rectangle((0, 0, size[0] - 1, size[1] - 1), outline=(206, 206, 212, 255), width=2)
    return back


def make_pictures(textures, strap, font_file):
    out = {}
    w, h = PANES["bg"][2:]
    back = make_screen.slate(w, h, 6).convert("RGBA")
    bands_on(back, textures, 0.40, 0.31)  # (the logo floats up to 43 pixels below the edge)
    out["bg"] = framed(back, 12, 2)
    out["logo"] = on(PANES["logo"][2:], (words(strap, FIRST_LINE, 227), None, 1), (words(strap, CLASSIC, 128), None, 31))
    w, h = PANES["conl"][2:]
    out["conl"] = on((w, h), (button((126, 38), "LAUNCHER", font_file, 19), None, (h - 38) // 2))
    w, h = PANES["conr"][2:]
    check = textures["check"].resize((129, 43), Image.LANCZOS)
    out["conr"] = on((w, h), (check, None, (h - 43) // 2))
    icon = icon_back(textures, (128, 96))
    icon.alpha_composite(on((128, 96), (words(strap, CTGP, 98), None, 3), (words(strap, CLASSIC, 98), None, 38)))
    out["icon1"] = icon
    icon = icon_back(textures, (120, 88))
    icon.alpha_composite(on((120, 88), (button((106, 32), "LAUNCHER", font_file, 16), None, 24)))
    out["icon2"] = icon
    return out


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--menus")
    parser.add_argument("--font")
    parser.add_argument("--out", default=".")
    parser.add_argument("--preview", action="store_true")
    parser.add_argument("--sound-only", action="store_true")
    args = parser.parse_args()
    os.makedirs(args.out, exist_ok=True)
    if not args.sound_only:
        if not args.menus or not args.font:
            parser.error("--menus and --font are needed for the pictures")
        with tempfile.TemporaryDirectory() as work:
            pictures = make_pictures(make_screen.load_textures(args.menus, work), load_strap(args.menus, work), os.path.join(args.font, "MPLUSRounded1c-ExtraBold.ttf"))
        for name, picture in pictures.items():
            want = PANES[name][2:] if name in PANES else {"icon1": (128, 96), "icon2": (120, 88)}[name]
            assert picture.size == tuple(want), (name, picture.size)
            picture.save(os.path.join(args.out, name + ".png"), optimize=True)
            print("%s.png: %d x %d" % (name, picture.width, picture.height))
        if args.preview:
            two = Image.new("RGB", (608 + 811 + 30, 456 * 2 + 10), (40, 40, 44))
            for row, y in enumerate(make_art.LOGO_FLOATS):
                two.paste(make_art.preview_banner(pictures, y, False), (0, row * 466))
                two.paste(make_art.preview_banner(pictures, y, True), (638, row * 466))
            two.save(os.path.join(args.out, "preview_banner.png"))
            icons = Image.new("RGB", (128 * 4 * 2 + 30, 96 * 4), (40, 40, 44))
            icons.paste(pictures["icon1"].convert("RGB").resize((512, 384), Image.NEAREST), (0, 0))
            icons.paste(pictures["icon2"].convert("RGB").resize((128, 96), Image.LANCZOS).resize((512, 384), Image.NEAREST), (542, 0))
            icons.save(os.path.join(args.out, "preview_icons.png"))
    make_art.make_sound(os.path.join(args.out, "sound.wav"), NOTES, CHORD)
    print("sound.wav: %d bytes" % os.path.getsize(os.path.join(args.out, "sound.wav")))


if __name__ == "__main__":
    main()
