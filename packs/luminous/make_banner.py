"""The Luminous Launcher's screen in the pack's own look, made from the pack's menu textures (2026-12-20):
python make_banner.py --menus <folder with the pack's Title.szs and MenuSingle.szs> [--out <folder>] [--preview]

Writes icon.png (128 x 48, the Homebrew Channel's) and screen4_3.png and screen16_9.png, 640 x 480 each: what lies behind everything the launcher draws
(source/ui.c, RRC_UI_LINES: menu entries from line 112 on, windows in the middle; in the lower bar the buttons' hints at the left, where the bar is higher,
what the chosen entry does at the right above the bar's line, as in the game's menus, and the versions under that line, left of the stars). The 16:9 one is
drawn 854 wide and squeezed to 640, as a console set to 16:9 stretches the picture back.
  - the single player menu's background (bg/timg/w.tpl: the mountains at night)
  - the menus' top bar with its spike and the bottom bar (tt_obi_top_curve_000, tt_obi_bottom_curve_000), the stars that the pack has in the bars' corners
    (tt_obi_check_000), and the title screen's LUMINOUS CT PACK (title/timg/tt_title_bokeboke.tpl) where the menus have their title: on the bar's wide left part
  (Launcher 0.11.0's pictures, banner4_3.png and banner16_9.png, also had a frame for its text console in the middle. The pack still has them, for a card
  with that launcher.)
--preview also writes preview4_3.png and preview16_9.png: the pictures as a TV shows them (the 16:9 one stretched).
The pictures go into the launcher (packs/luminous/screen4_3.png and screen16_9.png, built in) and into the pack (LumReduxBETA/Launcher/, which the launcher
reads first: a new look then comes with a beta). Needs Wiimm's SZS tools (wszst, wimgt) and Pillow."""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile

from PIL import Image, ImageDraw, ImageFilter

WIIMM = r"C:\Program Files\Wiimm\SZS"
TEXTURES = {  # name -> (archive, path in it)
    "night": ("MenuSingle", "bg/timg/w.tpl"),
    "top": ("Title", "bg/timg/tt_obi_top_curve_000.tpl"),
    "bottom": ("Title", "bg/timg/tt_obi_bottom_curve_000.tpl"),
    "stars": ("Title", "bg/timg/tt_obi_check_000.tpl"),
    "title": ("Title", "title/timg/tt_title_bokeboke.tpl"),
}
LOGO = (205, 92, 630, 298)  # LUMINOUS CT PACK with its line, in the 832 x 456 title picture
SPIKE = 350 / 983  # where the top bar's spike is, of its width
TOP_LEFT, TOP_RIGHT, TOP_HEIGHT = 88 / 133, 60 / 133, 115  # the top bar's lower edge left and right of the spike (of the texture's height), and its height here
BOTTOM_HEIGHT = 74
# An old TV shows less than the whole picture (up to some 20 lines less at the top and at the bottom): the bars are a little further
# in than in the game, so that the logo and what the launcher writes into the lower bar stay on it. Above and below them: black.
TOP_DOWN = 10
BOTTOM_UP = 8
BOTTOM_STEP = (258, 296, 400)  # the bottom bar's texture (935 wide): where its line steps down, and a place right of that, from which on it is only a line
STEP_AT = 216  # where that step begins on the screen (of 640, and of 854 on a 16:9 one): the launcher's hints end left of it


def run(*args):
    done = subprocess.run(args, capture_output=True, text=True)
    if done.returncode != 0:
        sys.exit("%s failed: %s" % (os.path.basename(args[0]), (done.stderr or done.stdout).strip()[:300]))


def load_textures(menus, work):
    pictures = {}
    for archive in sorted({a for a, _ in TEXTURES.values()}):
        run(os.path.join(WIIMM, "wszst.exe"), "extract", os.path.join(menus, archive + ".szs"), "-d", os.path.join(work, archive), "-q", "-o")
    for name, (archive, path) in TEXTURES.items():
        png = os.path.join(work, name + ".png")
        run(os.path.join(WIIMM, "wimgt.exe"), "decode", os.path.join(work, archive, *path.split("/")), "-d", png, "-q", "-o")
        pictures[name] = Image.open(png).convert("RGBA")
    return pictures


def logo_of(title, height, gain=1.0):
    """the title screen's logo, cut out: its dark surroundings to nothing, soft at the edges. gain: lighter, for a small one"""
    cut = title.crop(LOGO).convert("L")
    cut = cut.resize((round(cut.width * height / cut.height), height), Image.LANCZOS)
    light = cut.point(lambda v: 0 if v < 62 else min(255, round(((v - 62) / 150) ** 0.75 * 255 * gain)))  # the scene behind it is darker than that; the greys a little lighter
    edge = Image.new("L", cut.size, 0)
    ImageDraw.Draw(edge).rectangle((6, 4, cut.width - 7, cut.height - 5), fill=255)
    edge = edge.filter(ImageFilter.GaussianBlur(4))
    # the letters keep their own greys; how see-through follows how light a point is, so that the dark rest of the cut joins the bar's black
    alpha = Image.eval(light, lambda v: min(255, v * 3))
    alpha = Image.composite(alpha, Image.new("L", cut.size, 0), edge)
    logo = Image.merge("RGBA", (light, light, light, alpha))
    return logo


def compose(p, width):
    """the picture for a screen that shows it `width' wide (640 or 854) and 480 high"""
    height = 480
    canvas = Image.new("RGBA", (width, height), (0, 0, 0, 255))
    night = p["night"].resize((round(p["night"].width * height / p["night"].height), height), Image.LANCZOS)
    left = (night.width - width) // 2
    night = night.crop((left, 0, left + width, height)).point(lambda v: min(255, round(v * 1.2)))
    night.putalpha(255)
    canvas.alpha_composite(night)
    # darker where the rows and windows lie, so that the small texts on the picture itself read well
    shade = Image.new("L", (1, height), 0)
    for y in range(height):
        near = min(1.0, max(0.0, (y - 96) / 40), max(0.0, (410 - y) / 40))
        shade.putpixel((0, y), round(72 * min(1.0, near)))
    canvas.paste(Image.new("RGBA", (width, height), (0, 0, 0, 255)), mask=shade.resize((width, height)))

    top = p["top"].resize((width, TOP_HEIGHT), Image.LANCZOS)
    ImageDraw.Draw(canvas).rectangle((0, 0, width, TOP_DOWN), fill=(0, 0, 0, 255))
    ImageDraw.Draw(canvas).rectangle((0, height - BOTTOM_UP, width, height), fill=(0, 0, 0, 255))
    canvas.alpha_composite(top, (0, TOP_DOWN))
    # its step at the same place on both screens (the hints left of it are as wide on both); right of the step the bar is only a
    # line and a black band, which is stretched to the screen's edge
    bottom = p["bottom"].transpose(Image.FLIP_TOP_BOTTOM)
    begin, _, plain = BOTTOM_STEP
    stepped = bottom.crop((0, 0, plain, bottom.height)).resize((round(plain * STEP_AT / begin), BOTTOM_HEIGHT), Image.LANCZOS)
    rest = bottom.crop((plain, 0, bottom.width, bottom.height)).resize((width - stepped.width, BOTTOM_HEIGHT), Image.LANCZOS)
    canvas.alpha_composite(stepped, (0, height - BOTTOM_HEIGHT - BOTTOM_UP))
    canvas.alpha_composite(rest, (stepped.width, height - BOTTOM_HEIGHT - BOTTOM_UP))

    spike = round(SPIKE * width)
    bar_left = round(TOP_LEFT * TOP_HEIGHT)  # the bar's height left of the spike: 84
    logo = logo_of(p["title"], bar_left - 7)
    canvas.alpha_composite(logo, ((spike - 14 - logo.width) // 2 + 2, 3 + TOP_DOWN))

    bar_right = round(TOP_RIGHT * TOP_HEIGHT)  # right of it: 57
    stars = p["stars"]
    stars = stars.resize((round(stars.width * (bar_right - 6) / stars.height), bar_right - 6), Image.LANCZOS)
    canvas.alpha_composite(stars, (width - stars.width - 10, 2 + TOP_DOWN))
    small = stars.resize((stars.width * 5 // 9, stars.height * 5 // 9), Image.LANCZOS)
    canvas.alpha_composite(small, (width - small.width - 12, height - small.height - 5 - BOTTOM_UP + 2))  # (the lower left corner is the hints')

    if width != 640:
        canvas = canvas.resize((640, height), Image.LANCZOS)

    # grey: the night has next to no colour, and such a picture is less than half as big in the launcher's program, which the game
    # reads into 1 MB when it restarts through it
    return canvas.convert("L")


def icon_of(p):
    """the Homebrew Channel's picture: the logo on the bar's black, a line under it, a few stars"""
    icon = Image.new("RGBA", (128, 48), (0, 0, 0, 255))
    night = p["night"].resize((round(p["night"].width * 96 / p["night"].height), 96), Image.LANCZOS).crop((40, 30, 168, 78)).point(lambda v: min(255, round(v * 1.2)))
    night.putalpha(255)
    icon.alpha_composite(night)
    logo = logo_of(p["title"], 44, 1.9)
    icon.alpha_composite(logo, (3, 2))
    stars = p["stars"].resize((round(p["stars"].width * 11 / p["stars"].height), 11), Image.LANCZOS)
    icon.alpha_composite(stars, (128 - stars.width - 2, 34))
    ImageDraw.Draw(icon).rectangle((0, 0, 127, 47), outline=(206, 206, 212, 255), width=1)
    return icon.convert("RGB")


def preview(banner, wide, to):
    """as on a TV"""
    picture = banner.copy()
    if wide:
        picture = picture.resize((854, 480), Image.LANCZOS)
    picture.save(to)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--menus", required=True)
    parser.add_argument("--out", default=".")
    parser.add_argument("--preview", action="store_true")
    args = parser.parse_args()
    work = tempfile.mkdtemp(prefix="launcher-theme-")
    try:
        p = load_textures(args.menus, work)
        os.makedirs(args.out, exist_ok=True)
        icon = icon_of(p)
        icon.save(os.path.join(args.out, "icon.png"), optimize=True)
        print("%s: %d x %d" % (os.path.join(args.out, "icon.png"), icon.width, icon.height))
        for name, width in (("4_3", 640), ("16_9", 854)):
            banner = compose(p, width)
            to = os.path.join(args.out, "screen%s.png" % name)
            banner.save(to, optimize=True)
            print("%s: %d x %d, %d bytes" % (to, banner.width, banner.height, os.path.getsize(to)))
            if args.preview:
                preview(banner, width != 640, os.path.join(args.out, "preview%s.png" % name))
    finally:
        shutil.rmtree(work, ignore_errors=True)


main()
