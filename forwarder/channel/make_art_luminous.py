"""The pictures of Luminous Redux's channel (the Wii Menu's banner and icon): the pack's logo, LAUNCHER and the stars on one centre line, over moonlit
mountains.   python make_art_luminous.py --logo <logo.png> --scene <scene.png> --stars <tt_obi_check_000.png> --out <folder> [--preview <picture.png>]
  --logo    LUMINOUS CT PACK with a clear background (WheelWizard/Resources/Packs/luminous-logo.png of the packs' PC launcher)
  --scene   the PC launcher's mountains, 2240 x 1400, without anybody in the sky
  --stars   the pack's stars, from its Title.szs (bg/timg/tt_obi_check_000.tpl)
The sizes and places below are what pack_channel.ps1 gives the layout (-Place, -PaneSize, -Wide: README.md has the lines). The pictures of the banner have true
proportions: the Wii Menu keeps them on a 4:3 and on a 16:9 screen (-Wide), so bg.png is wider than a 4:3 screen, which shows its middle. The icon
is stretched to 16:9 by the Wii Menu, and is drawn a little narrow, half-way between. The sound is make_art.py's (--sound-only)."""
import argparse
import os

from PIL import Image, ImageDraw, ImageFilter, ImageFont

SCREEN = (608, 456)
WIDE = 4 / 3  # how much wider a 16:9 screen is
PANES = {  # centre (x to the right, y up) and size in the layout, size of the picture
    "bg": ((0, 56), (820, 348), (564, 316)),
    "logo": ((0, 120), (292, 210), (272, 196)),  # LAUNCHER is in it, so that it comes down and floats with the logo; its top is empty (the animation sets its middle)
    "conl": ((0, 0), (8, 8), (8, 8)),  # nothing: the template's place for a small picture
    "conr": ((0, -86), (128, 44), (128, 44)),
}
LOGO_FLOATS = (120, 140)
LOGO_LINE = 0.955  # the logo's own underline begins below this part of its height: LAUNCHER goes there instead
LINE, TAB, TAB_HALF, SLOPE = -76, -58, 88, 16  # the white line's height at the sides and over the stars, the tab's half width, its slopes
WORD_GAP = 4  # between CT PACK's glow and LAUNCHER
BIG = 4  # drawn this much larger, then scaled down


def fit(picture, size, margin=0):
    """the picture as large as it goes into the size, in its middle (by what can be seen of it)"""
    box = picture.getchannel("A").point(lambda v: 255 if v > 24 else 0).getbbox()
    picture = picture.crop(box)
    k = min((size[0] - 2 * margin) / picture.width, (size[1] - 2 * margin) / picture.height)
    picture = picture.resize((round(picture.width * k), round(picture.height * k)), Image.LANCZOS)
    out = Image.new("RGBA", size, (0, 0, 0, 0))
    out.alpha_composite(picture, ((size[0] - picture.width) // 2, (size[1] - picture.height) // 2))
    return out


def shadow(picture, blur, strength, colour=(2, 5, 12)):
    a = picture.getchannel("A").filter(ImageFilter.GaussianBlur(blur)).point(lambda v: min(255, round(v * strength)))
    out = Image.new("RGBA", picture.size, colour + (0,))
    out.putalpha(a)
    out.alpha_composite(picture)
    return out


def gradient(size, top, bottom):
    g = Image.new("RGBA", (1, size[1]))
    for y in range(size[1]):
        t = y / max(1, size[1] - 1)
        g.putpixel((0, y), tuple(round(a + (b - a) * t) for a, b in zip(top, bottom)) + (255,))
    return g.resize(size)


def word(text, size, height, space=2.6):
    """LAUNCHER in the manner of the logo's CT PACK: slanted, white below and blue above, a dark edge"""
    w, h = size[0] * BIG, size[1] * BIG
    font = ImageFont.truetype("seguibl.ttf", round(height * BIG * 1.38))
    mask = Image.new("L", (w * 2, h), 0)
    d = ImageDraw.Draw(mask)
    x = w // 2
    for c in text:  # a little space between the letters
        d.text((x, h // 2), c, font=font, fill=255, anchor="lm")
        x += d.textlength(c, font=font) + space * BIG
    slant = 0.20
    mask = mask.transform(mask.size, Image.AFFINE, (1, slant, -slant * h / 2, 0, 1, 0), Image.BICUBIC)
    box = mask.getbbox()
    letters = mask.crop(box)
    mask = Image.new("L", (w, h), 0)
    mask.paste(letters, ((w - letters.width) // 2, (h - letters.height) // 2))
    edge = mask.filter(ImageFilter.MaxFilter(4 * BIG // 2 * 2 + 1)).filter(ImageFilter.GaussianBlur(BIG * 0.5))
    out = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    out.paste(Image.new("RGBA", (w, h), (11, 20, 36, 255)), mask=edge)
    g = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    top = (h - letters.height) // 2
    g.paste(gradient((w, letters.height), (160, 190, 228), (255, 255, 255)), (0, top))
    out = Image.composite(Image.merge("RGBA", g.split()[:3] + (mask.point(lambda v: 255 if v else 0),)), out, mask)
    out.putalpha(Image.eval(edge, lambda v: v))
    return shadow(out.resize(size, Image.LANCZOS), 2.5, 1.1)


def logo_with_word(logo, size):
    """the logo without its underline, LAUNCHER right under CT PACK, the two at the bottom of the picture"""
    k = 4
    w, h = size[0] * k, size[1] * k
    logo = logo.crop(logo.getchannel("A").point(lambda v: 255 if v > 24 else 0).getbbox())
    logo = logo.crop((0, 0, logo.width, round(logo.height * LOGO_LINE)))
    logo = logo.crop(logo.getchannel("A").point(lambda v: 255 if v > 24 else 0).getbbox())
    logo = logo.resize((w - 2 * k, round(logo.height * (w - 2 * k) / logo.width)), Image.LANCZOS)
    launcher = word("LAUNCHER", (w // BIG, 60), 28, 1.8)
    launcher = launcher.resize((launcher.width * BIG, launcher.height * BIG), Image.LANCZOS) if BIG != 1 else launcher
    seen = launcher.getchannel("A").point(lambda v: 255 if v > 200 else 0).getbbox()
    out = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    top = h - 3 * k - (seen[3] - seen[1])  # where LAUNCHER's letters begin
    out.alpha_composite(logo, (k, top - WORD_GAP * k - logo.height))
    layer = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    layer.paste(launcher, ((w - seen[0] - seen[2]) // 2, top - seen[1]))
    out.alpha_composite(layer)
    return out.resize(size, Image.LANCZOS)


def scene_part(scene, size, box):
    return scene.convert("RGB").crop(box).resize(size, Image.LANCZOS).convert("RGBA")


def background(scene):
    (cx, cy), (pw, ph), size = PANES["bg"]
    w, h = 2 * size[0], 2 * size[1]
    kx, ky = w / pw, h / ph
    to = lambda x, y: ((x - cx + pw / 2) * kx, (cy + ph / 2 - y) * ky)
    sw = scene.width
    high = round(sw * ph / pw)
    canvas = scene_part(scene, (w, h), (0, 96, sw, 96 + high))
    # a soft light behind the logo
    glow = Image.new("L", (w, h), 0)
    x, y = to(0, 118)
    ImageDraw.Draw(glow).ellipse((x - 190 * kx, y - 74 * ky, x + 190 * kx, y + 74 * ky), fill=92)
    canvas.paste(Image.new("RGBA", (w, h), (92, 136, 200, 255)), mask=glow.filter(ImageFilter.GaussianBlur(44 * kx)))
    # the bar below, its line stepping up over the stars, the same on both sides
    line = [to(-pw, LINE), to(-TAB_HALF - SLOPE, LINE), to(-TAB_HALF, TAB), to(TAB_HALF, TAB), to(TAB_HALF + SLOPE, LINE), to(pw, LINE)]
    bar = Image.new("L", (w, h), 0)
    ImageDraw.Draw(bar).polygon(line + [(w, h), (0, h)], fill=255)
    fade = gradient((w, h), (0, 0, 0), (0, 0, 0))
    fade.paste(gradient((w, round(60 * ky)), (12, 20, 36), (4, 7, 14)), (0, round(line[2][1])))
    dark = Image.new("L", (w, h), 0)  # darker towards the line
    d = ImageDraw.Draw(dark)
    for i in range(round(70 * ky)):
        d.line((0, line[0][1] - i, w, line[0][1] - i), fill=round(150 * (1 - i / (70 * ky)) ** 1.5))
    canvas.paste(Image.new("RGBA", (w, h), (4, 7, 14, 255)), mask=dark)
    canvas.paste(fade, mask=bar)
    light = Image.new("L", (w, h), 0)
    ImageDraw.Draw(light).line(line, fill=255, width=9, joint="curve")
    canvas.paste(Image.new("RGBA", (w, h), (120, 180, 255, 255)), mask=light.filter(ImageFilter.GaussianBlur(9)).point(lambda v: min(255, round(v * 1.1))))
    thin = Image.new("L", (w, h), 0)
    ImageDraw.Draw(thin).line(line, fill=255, width=4, joint="curve")
    canvas.paste(Image.new("RGBA", (w, h), (238, 245, 255, 255)), mask=thin)
    out = canvas.resize(size, Image.LANCZOS)
    out.putalpha(255)
    return out


def icon(scene, size, parts):
    """parts: (picture, height of its middle 0..1, width, height)"""
    w, h = size[0] * BIG, size[1] * BIG
    out = scene_part(scene, (w, h), (500, 60, 500 + 1290, 60 + 860))
    out.alpha_composite(Image.new("RGBA", (w, h), (4, 8, 18, 70)))
    narrow = WIDE ** -0.5
    for picture, middle, pw, ph in parts:
        p = fit(picture, (round(pw * BIG * w / (128 * BIG)), round(ph * BIG * h / (96 * BIG))))
        p = p.resize((round(p.width * narrow), p.height), Image.LANCZOS)
        layer = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        layer.alpha_composite(p, ((w - p.width) // 2, round(h * middle - p.height / 2)))
        out.alpha_composite(shadow(layer, 3 * BIG, 0.9))
    out = out.resize(size, Image.LANCZOS)
    out.putalpha(255)
    return out


def preview(pictures, logo_y, wide):
    k = 2
    sw = round(SCREEN[0] * (WIDE if wide else 1))
    screen = Image.new("RGBA", (sw * k, SCREEN[1] * k), (0, 0, 0, 255))
    for name in ("bg", "logo", "conl", "conr"):
        (x, y), (w, h), _ = PANES[name]
        p = pictures[name].resize((w * k, h * k), Image.BICUBIC)
        layer = Image.new("RGBA", screen.size, (0, 0, 0, 0))
        layer.paste(p, (round((sw / 2 + x - w / 2) * k), round((228 - (logo_y if name == "logo" else y) - h / 2) * k)))
        screen.alpha_composite(layer)
    ImageDraw.Draw(screen).rectangle((0, (228 + 114) * k, sw * k, 456 * k), fill=(205, 208, 205, 255))  # the Wii Menu's own buttons are there
    return screen.convert("RGB")


def main():
    a = argparse.ArgumentParser()
    for n in ("logo", "scene", "stars", "out"):
        a.add_argument("--" + n, required=True)
    a.add_argument("--preview")
    a = a.parse_args()
    logo, scene, stars = Image.open(a.logo).convert("RGBA"), Image.open(a.scene), Image.open(a.stars).convert("RGBA")
    assert scene.size == (2240, 1400), scene.size
    pictures = {"bg": background(scene), "logo": logo_with_word(logo, PANES["logo"][2]), "conl": Image.new("RGBA", PANES["conl"][2], (0, 0, 0, 0)),
                "conr": shadow(fit(stars, PANES["conr"][2], 3), 2, 1.2)}
    pictures["icon1"] = icon(scene, (128, 96), [(logo, 0.49, 132, 68)])
    pictures["icon2"] = Image.new("RGBA", (120, 88), (0, 0, 0, 0))  # the template fades it in over icon1: nothing, so the icon is always the logo
    os.makedirs(a.out, exist_ok=True)
    for name, p in pictures.items():
        p.save(os.path.join(a.out, name + ".png"))
        print("%s.png: %d x %d" % (name, p.width, p.height))
    if a.preview:
        sheet = Image.new("RGB", (1622 + 20 + 1216, 912 + 20 + 400), (60, 60, 64))
        sheet.paste(preview(pictures, LOGO_FLOATS[0], True), (0, 0))
        sheet.paste(preview(pictures, LOGO_FLOATS[1], False), (1642, 0))
        for i, n in enumerate(("icon1", "icon2")):
            sheet.paste(pictures[n].convert("RGB").resize((680, 384), Image.LANCZOS), (i * 700, 932))
            sheet.paste(pictures[n].convert("RGB").resize((256, 192), Image.LANCZOS), (1450 + i * 280, 932))
        sheet.save(a.preview)


if __name__ == "__main__":
    main()
