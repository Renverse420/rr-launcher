"""The CTGP Classic Launcher's screen in the look of the pack's menus:

    python make_screen.py --menus <folder with the pack's Title.szs> --font <folder with MPLUSRounded1c-ExtraBold.ttf> [--out <folder>]

Writes banner4_3.png and banner16_9.png, 640 x 480 each: what lies behind everything that source/ui.c draws. The 16:9 one is drawn 854 wide and squeezed to
640, as a console set to 16:9 makes the TV stretch it back. And icon.png, 128 x 48, for the Homebrew Channel.
  - slate grey with fine lines and a faint ring, as behind the pack's title screen (drawn here)
  - the menus' bands with their orange line, and the checkers in their corners: the pack's own textures (bg/timg/tt_obi_*.tpl in Title.szs)
  - the pack's name where its menus have their title; the font is M PLUS Rounded 1c (assets/ui_font)
Both pictures also lie in the pack (ctgpclassicB/Launcher), where the launcher takes them from first. Needs Wiimm's SZS tools (wszst, wimgt) and Pillow."""
import argparse
import os
import subprocess
import sys
import tempfile

from PIL import Image, ImageDraw, ImageFont

WIIMM = r"C:\Program Files\Wiimm\SZS"
BAND = 0.60  # the bands' textures on a 480 line screen
NAME = "CTGP Classic"
CREAM = (250, 214, 192)


def run(*args):
    done = subprocess.run(args, capture_output=True, text=True)
    if done.returncode != 0:
        sys.exit("%s failed: %s" % (os.path.basename(args[0]), (done.stderr or done.stdout).strip()[:300]))


def load_textures(menus, work):
    run(os.path.join(WIIMM, "wszst.exe"), "extract", os.path.join(menus, "Title.szs"), "-d", os.path.join(work, "Title"), "-q", "-o")
    pictures = {}
    for name in ("top_left", "top_curve", "top_right", "bottom_left", "bottom_curve", "bottom_right", "check"):
        tpl = os.path.join(work, "Title", "bg", "timg", "tt_obi_%s_000.tpl" % name)
        png = os.path.join(work, name + ".png")
        run(os.path.join(WIIMM, "wimgt.exe"), "decode", tpl, "-d", png, "-q", "-o")
        pictures[name] = Image.open(png).convert("RGBA")
    return pictures


def slate(width, height, step=8):
    """grey-blue, lightest in the middle, every second group of lines a little darker, and half a ring"""
    picture = Image.new("RGB", (width, height))
    draw = ImageDraw.Draw(picture)
    for y in range(height):
        near = max(0.0, 1 - abs(y - height * 0.52) / (height * 0.52)) ** 0.9
        colour = [a + (b - a) * near for a, b in zip((30, 31, 40), (84, 88, 108))]
        if y % step < step // 2:
            colour = [v * 0.91 for v in colour]
        draw.line((0, y, width, y), fill=tuple(round(v) for v in colour))
    ring = Image.new("L", (width * 2, height * 2), 0)
    pen = ImageDraw.Draw(ring)
    cx, cy, unit = width * 2 * 0.86, height * 2 * 0.56, height * 2 / 960
    for radius, thick, value in ((430, 96, 60), (300, 14, 34)):
        r, t = radius * unit, round(thick * unit)
        pen.ellipse((cx - r, cy - r, cx + r, cy + r), outline=value, width=max(1, t))
    ring = ring.resize((width, height), Image.LANCZOS)
    picture.paste(Image.new("RGB", picture.size, (255, 120, 60)), (0, 0), ring.point(lambda v: round(v * 0.5)))
    return picture


def band(textures, name, width):
    """left part, curve, right part, as the menus' layout puts them side by side"""
    left, curve, right = (textures["%s_%s" % (name, part)] for part in ("left", "curve", "right"))
    h, cw, at = round(curve.height * BAND), round(curve.width * BAND), round(width * 0.40)
    out = Image.new("RGBA", (width, h), (0, 0, 0, 0))
    out.paste(left.resize((at + 1, h), Image.LANCZOS), (0, 0))
    out.paste(curve.resize((cw, h), Image.LANCZOS), (at, 0))
    out.paste(right.resize((width - at - cw + 1, h), Image.LANCZOS), (at + cw - 1, 0))
    return out


def name_on(picture, at, text, font, edge):
    """silver letters with a dark edge, as the menus' titles"""
    draw = ImageDraw.Draw(picture)
    draw.text(at, text, font=font, fill=(14, 12, 14), anchor="ls", stroke_width=edge, stroke_fill=(14, 12, 14))
    mask = Image.new("L", picture.size, 0)
    ImageDraw.Draw(mask).text(at, text, font=font, fill=255, anchor="ls")
    _, top, _, bottom = mask.getbbox()
    silver = Image.new("RGB", picture.size)
    pen = ImageDraw.Draw(silver)
    for y in range(top, bottom):
        t = (y - top) / max(1, bottom - top - 1)
        pen.line((0, y, picture.width, y), fill=tuple(round(a + (b - a) * t) for a, b in zip((255, 255, 255), (172, 178, 194))))
    picture.paste(silver, (0, 0), mask)


def screen(textures, width, font_file):
    picture = slate(width, 480)
    top = band(textures, "top", width)
    picture.paste(top, (0, 0), top)
    bottom = band(textures, "bottom", width).transpose(Image.FLIP_TOP_BOTTOM)
    picture.paste(bottom, (0, 480 - bottom.height + 18), bottom)
    check = textures["check"].resize((132, 44), Image.LANCZOS)
    cream = Image.new("RGBA", check.size, CREAM + (255,))
    cream.putalpha(check.getchannel("A"))
    picture.paste(cream, (width - 144, -4), cream)
    low = textures["check"].resize((120, 40), Image.LANCZOS)
    picture.paste(low, (width - 132, 452), low)
    name_on(picture, (30, 48), NAME, ImageFont.truetype(font_file, 33), 3)
    return picture


def icon(textures, font_file):
    k = 4
    picture = slate(128 * k, 48 * k, 4 * k)
    top = band(textures, "top", 128 * k)
    top = top.crop((0, 0, top.width, top.height)).resize((128 * k, round(top.height * 0.62)), Image.LANCZOS)
    picture.paste(top, (0, 0 - round(10 * k / 4)), top)
    check = textures["check"].resize((34 * k, 12 * k), Image.LANCZOS)
    picture.paste(check, (95 * k, 36 * k), check)
    for text, size, y in (("CTGP", 22, 22), ("Classic", 18, 41)):
        font = ImageFont.truetype(font_file, size * k)
        name_on(picture, (8 * k, y * k), text, font, 2 * k)
    return picture.resize((128, 48), Image.LANCZOS)


def main():
    options = argparse.ArgumentParser()
    options.add_argument("--menus", required=True)
    options.add_argument("--font", required=True)
    options.add_argument("--out", default=os.path.dirname(os.path.abspath(__file__)))
    args = options.parse_args()
    font_file = os.path.join(args.font, "MPLUSRounded1c-ExtraBold.ttf")
    with tempfile.TemporaryDirectory() as work:
        textures = load_textures(args.menus, work)
    screen(textures, 640, font_file).save(os.path.join(args.out, "banner4_3.png"), optimize=True)
    screen(textures, 854, font_file).resize((640, 480), Image.LANCZOS).save(os.path.join(args.out, "banner16_9.png"), optimize=True)
    icon(textures, font_file).save(os.path.join(args.out, "icon.png"), optimize=True)
    for name in ("banner4_3.png", "banner16_9.png", "icon.png"):
        print("%s: %d bytes" % (name, os.path.getsize(os.path.join(args.out, name))))


if __name__ == "__main__":
    main()
