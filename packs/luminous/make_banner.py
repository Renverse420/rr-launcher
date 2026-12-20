"""The Luminous Launcher's screen in the pack's own look, made from the pack's menu textures (2026-12-20):
python make_banner.py --menus <folder with the pack's Title.szs and MenuSingle.szs> [--out <folder>] [--preview]

Writes icon.png (128 x 48, the Homebrew Channel's) and banner4_3.png and banner16_9.png, 640 x 480 each: what the launcher draws behind its text console (the fork's source/gui.c: the console is 502 x 300
at 70, 114, whatever the screen's shape). The 16:9 one is drawn 854 wide and squeezed to 640, as a console set to 16:9 stretches the picture back.
  - the single player menu's background (bg/timg/w.tpl: the mountains at night)
  - the menus' top bar with its spike and the bottom bar (tt_obi_top_curve_000, tt_obi_bottom_curve_000), the stars that the pack has in the bars' corners
    (tt_obi_check_000), and the title screen's LUMINOUS CT PACK (title/timg/tt_title_bokeboke.tpl) where the menus have their title: on the bar's wide left part
  - the console's frame in the style of the game's windows: dark, with a thin light line
--preview also writes preview4_3.png and preview16_9.png: the pictures as a TV shows them (the 16:9 one stretched), with some text where the console is.
The pictures go into the launcher (packs/luminous/banner4_3.png and banner16_9.png, built in) and into the pack (LumReduxBETA/Launcher/, which the launcher
reads first: a new look then comes with a beta). Needs Wiimm's SZS tools (wszst, wimgt) and Pillow."""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile

from PIL import Image, ImageDraw, ImageFilter, ImageFont

WIIMM = r"C:\Program Files\Wiimm\SZS"
CONSOLE = (70, 114, 502, 300)  # x, y, width, height in the 640 x 480 picture (source/gui.c)
TEXTURES = {  # name -> (archive, path in it)
    "night": ("MenuSingle", "bg/timg/w.tpl"),
    "top": ("Title", "bg/timg/tt_obi_top_curve_000.tpl"),
    "bottom": ("Title", "bg/timg/tt_obi_bottom_curve_000.tpl"),
    "stars": ("Title", "bg/timg/tt_obi_check_000.tpl"),
    "title": ("Title", "title/timg/tt_title_bokeboke.tpl"),
}
LOGO = (205, 92, 630, 298)  # LUMINOUS CT PACK with its line, in the 832 x 456 title picture
SPIKE = 350 / 983  # where the top bar's spike is, of its width
TOP_LEFT, TOP_RIGHT, TOP_HEIGHT = 88 / 133, 60 / 133, 140  # the top bar's lower edge left and right of the spike (of the texture's height), and its height here
BOTTOM_HEIGHT = 64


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
    night = night.crop((left, 0, left + width, height)).point(lambda v: min(255, round(v * 1.35)))
    night.putalpha(255)
    canvas.alpha_composite(night)

    top = p["top"].resize((width, TOP_HEIGHT), Image.LANCZOS)
    canvas.alpha_composite(top)
    bottom = p["bottom"].transpose(Image.FLIP_TOP_BOTTOM).resize((width, BOTTOM_HEIGHT), Image.LANCZOS)
    canvas.alpha_composite(bottom, (0, height - BOTTOM_HEIGHT))

    spike = round(SPIKE * width)
    bar_left = round(TOP_LEFT * TOP_HEIGHT)  # the bar's height left of the spike: 84
    logo = logo_of(p["title"], bar_left - 7)
    canvas.alpha_composite(logo, ((spike - 14 - logo.width) // 2 + 2, 3))

    bar_right = round(TOP_RIGHT * TOP_HEIGHT)  # right of it: 57
    stars = p["stars"]
    stars = stars.resize((round(stars.width * (bar_right - 6) / stars.height), bar_right - 6), Image.LANCZOS)
    canvas.alpha_composite(stars, (width - stars.width - 10, 2))
    small = stars.resize((stars.width * 2 // 3, stars.height * 2 // 3), Image.LANCZOS).transpose(Image.FLIP_LEFT_RIGHT)
    canvas.alpha_composite(small, (8, height - small.height - 4))

    if width != 640:
        canvas = canvas.resize((640, height), Image.LANCZOS)

    # the console's frame, in the picture's own 640: the console doesn't move with the screen's shape
    x, y, w, h = CONSOLE
    draw = ImageDraw.Draw(canvas)
    draw.rounded_rectangle((x - 12, y - 14, x + w + 11, y + h + 13), radius=10, fill=(22, 22, 24, 255), outline=(206, 206, 212, 255), width=2)
    draw.rounded_rectangle((x - 7, y - 9, x + w + 6, y + h + 8), radius=6, fill=(0, 0, 0, 255), outline=(70, 70, 76, 255), width=1)
    return canvas.convert("RGB")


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
    """as on a TV, with text where the console writes"""
    picture = banner.copy()
    draw = ImageDraw.Draw(picture)
    try:
        font = ImageFont.truetype("consola.ttf", 15)
    except OSError:
        font = ImageFont.load_default()
    x, y, w, h = CONSOLE
    rows = {1: ">> Launch Game", 3: "   Save folder  On", 4: "    sd:/riivolution/save/RetroWFC_NoVR/RMCP", 7: "   Save changes", 9: "   Exit", 16: "  Use the D-Pad to navigate.", }
    for row, text in rows.items():
        draw.text((x + 2, y + (row - 1) * 16), text, font=font, fill=(255, 255, 255) if row == 1 else (190, 190, 190))
    draw.text((x + w - 150, y + 15 * 16), "Beta 129", font=font, fill=(190, 190, 190))
    draw.text((x + w - 150, y + 16 * 16), "Launcher: 0.10.0", font=font, fill=(190, 190, 190))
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
            to = os.path.join(args.out, "banner%s.png" % name)
            banner.save(to, optimize=True)
            print("%s: %d x %d, %d bytes" % (to, banner.width, banner.height, os.path.getsize(to)))
            if args.preview:
                preview(banner, width != 640, os.path.join(args.out, "preview%s.png" % name))
    finally:
        shutil.rmtree(work, ignore_errors=True)


main()
