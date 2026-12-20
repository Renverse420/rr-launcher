"""The pictures and the sound of the Luminous Launcher's channel (the Wii Menu's banner and icon), made from the pack's own menu textures:
python make_art.py --menus <folder with the pack's Title.szs and MenuSingle.szs> --out <folder> [--preview]
python make_art.py --sound-only --out <folder>        only sound.wav (the pictures made last time are in luminous/)

The channel's banner uses the layout of the template that custom channels have used for years (the Virtual Console's Super Nintendo one: Retro Rewind's
channel has it too), untouched: a 608 x 456 screen with a picture (590 x 332, its top at the screen's top), a logo that comes down from above and then
floats (239 x 78), and two small pictures to the right below it that shake for a moment now and then (136 x 88, 141 x 73); the icon is 128 x 96 with a second
picture (120 x 88) that fades in and out over it. So only pictures of exactly those sizes are made here:
  bg.png      the pack's night mountains in a thin frame, the menus' bottom bar under them, stars in the corner
  logo.png    the title screen's LUMINOUS CT PACK
  conl.png    the word LAUNCHER        conr.png   the pack's stars
  icon1.png   the logo on the mountains        icon2.png   LAUNCHER and stars on them
  sound.wav   four soft notes going up (made here from sine waves: nobody's recording), 44100 Hz, 16 bits, stereo, as the template's sound is
--preview also writes preview_4_3.png and preview_16_9.png (the banner as the Wii Menu shows it once the logo has come down) and preview_icons.png.
Needs Wiimm's SZS tools (wszst, wimgt) and Pillow."""
import argparse
import math
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import wave

from PIL import Image, ImageDraw, ImageFilter, ImageFont

WIIMM = r"C:\Program Files\Wiimm\SZS"
TEXTURES = {  # name -> (archive, path in it)
    "night": ("MenuSingle", "bg/timg/w.tpl"),
    "bottom": ("Title", "bg/timg/tt_obi_bottom_curve_000.tpl"),
    "stars": ("Title", "bg/timg/tt_obi_check_000.tpl"),
    "title": ("Title", "title/timg/tt_title_bokeboke.tpl"),
}
LOGO = (205, 92, 630, 298)  # LUMINOUS CT PACK with its line, in the 832 x 456 title picture
SCREEN = (608, 456)  # the banner's layout; its panes by their centres (x to the right, y up) and sizes, as banner.brlyt has them
PANES = {"bg": (0, 56, 590, 332), "logo": (-81, 120, 239, 78), "conl": (87, 20, 136, 88), "conr": (169, -34, 141, 73)}
LOGO_FLOATS = (120, 140)  # the logo's y in banner_Loop.brlan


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
    light = cut.point(lambda v: 0 if v < 62 else min(255, round(((v - 62) / 150) ** 0.75 * 255 * gain)))
    edge = Image.new("L", cut.size, 0)
    ImageDraw.Draw(edge).rectangle((6, 4, cut.width - 7, cut.height - 5), fill=255)
    edge = edge.filter(ImageFilter.GaussianBlur(4))
    alpha = Image.eval(light, lambda v: min(255, v * 3))
    alpha = Image.composite(alpha, Image.new("L", cut.size, 0), edge)
    return Image.merge("RGBA", (light, light, light, alpha))


def shadowed(picture, blur=3, strength=200):
    """the picture on a soft dark shadow of itself, so that it reads on anything"""
    shadow = Image.new("RGBA", picture.size, (0, 0, 0, 0))
    a = picture.getchannel("A").filter(ImageFilter.GaussianBlur(blur)).point(lambda v: min(255, v * strength // 100))
    shadow.putalpha(a)
    shadow.alpha_composite(picture)
    return shadow


def night_of(night, size, gain, left=0.5, zoom=1.0):
    """the mountains, filling `size', lighter (they are nearly black as the menus have them); left: which part, 0 to 1"""
    w, h = size
    scale = max(w / night.width, h / night.height) * zoom
    big = night.resize((math.ceil(night.width * scale), math.ceil(night.height * scale)), Image.LANCZOS)
    x = round((big.width - w) * left)
    part = big.crop((x, 0, x + w, h)).convert("RGB").point(lambda v: min(255, round(v * gain + 6)))
    return part.convert("RGBA")


def word(text, size, height, fonts=("ariblk.ttf", "arialbd.ttf")):
    """a word in the logo's manner: heavy slanted letters, light outline, grey inside, on nothing"""
    font = None
    for name in fonts:
        try:
            font = ImageFont.truetype(name, height * 4)
            break
        except OSError:
            pass
    if font is None:
        font = ImageFont.load_default()
    big = Image.new("L", (size[0] * 8, size[1] * 4), 0)
    draw = ImageDraw.Draw(big)
    box = draw.textbbox((0, 0), text, font=font)
    draw.text(((big.width - (box[2] - box[0])) // 2 - box[0], (big.height - (box[3] - box[1])) // 2 - box[1]), text, font=font, fill=255)
    slant = 0.18  # to the right at the top
    big = big.transform(big.size, Image.AFFINE, (1, slant, -slant * big.height / 2, 0, 1, 0), Image.BICUBIC)
    box = big.getbbox()
    letters = big.crop(box)
    scale = min((size[0] - 10) / letters.width, (size[1] - 10) / letters.height)
    letters = letters.resize((max(1, round(letters.width * scale)), max(1, round(letters.height * scale))), Image.LANCZOS)
    mask = Image.new("L", size, 0)
    mask.paste(letters, ((size[0] - letters.width) // 2, (size[1] - letters.height) // 2))
    outline = mask.filter(ImageFilter.MaxFilter(5))
    inside = Image.new("L", size, 0)
    for y in range(size[1]):  # lighter at the top, as the logo's letters are
        ImageDraw.Draw(inside).line((0, y, size[0], y), fill=round(255 - 80 * y / size[1]))
    out = Image.new("RGBA", size, (0, 0, 0, 0))
    out.paste(Image.new("RGBA", size, (245, 245, 248, 255)), mask=outline)
    grey = Image.merge("RGBA", (inside, inside, inside, mask))
    out.alpha_composite(grey)
    return shadowed(out, 3, 220)


def stars_of(stars, size, flip=False):
    s = stars.transpose(Image.FLIP_LEFT_RIGHT) if flip else stars
    scale = min((size[0] - 8) / s.width, (size[1] - 8) / s.height)
    s = s.resize((round(s.width * scale), round(s.height * scale)), Image.LANCZOS)
    out = Image.new("RGBA", size, (0, 0, 0, 0))
    out.alpha_composite(s, ((size[0] - s.width) // 2, (size[1] - s.height) // 2))
    return shadowed(out, 2, 160)


def background(p):
    w, h = PANES["bg"][2:]
    bar = 46
    canvas = Image.new("RGBA", (w, h), (0, 0, 0, 255))
    canvas.alpha_composite(night_of(p["night"], (w, h - bar + 14), 2.3, 0.35, 1.2))
    # darker towards the top left, where the logo floats, and at the very top
    shade = Image.new("L", (w, h), 0)
    d = ImageDraw.Draw(shade)
    for y in range(70):
        d.line((0, y, w, y), fill=round(120 * (1 - y / 70)))
    canvas.paste(Image.new("RGBA", (w, h), (0, 0, 0, 255)), mask=shade)
    bottom = p["bottom"].transpose(Image.FLIP_TOP_BOTTOM).resize((w, bar), Image.LANCZOS)
    canvas.alpha_composite(bottom, (0, h - bar))
    small = p["stars"].resize((round(p["stars"].width * 22 / p["stars"].height), 22), Image.LANCZOS)
    canvas.alpha_composite(small.transpose(Image.FLIP_LEFT_RIGHT), (10, h - small.height - 6))
    # a thin light frame with round corners; outside it nothing (the screen is black there)
    frame = Image.new("L", (w, h), 0)
    ImageDraw.Draw(frame).rounded_rectangle((0, 0, w - 1, h - 1), radius=12, fill=255)
    canvas.putalpha(frame)
    ImageDraw.Draw(canvas).rounded_rectangle((1, 1, w - 2, h - 2), radius=11, outline=(206, 206, 212, 255), width=2)
    return canvas


def icon_back(p, size, left):
    back = night_of(p["night"], size, 2.3, left)
    ImageDraw.Draw(back).rectangle((0, 0, size[0] - 1, size[1] - 1), outline=(206, 206, 212, 255), width=2)
    return back


def make_pictures(p):
    out = {"bg": background(p)}
    lw, lh = PANES["logo"][2:]
    logo = logo_of(p["title"], lh - 4, 1.35)
    pane = Image.new("RGBA", (lw, lh), (0, 0, 0, 0))
    pane.alpha_composite(logo, ((lw - logo.width) // 2, 2))
    out["logo"] = shadowed(pane, 4, 230)
    out["conl"] = word("LAUNCHER", PANES["conl"][2:], 30)
    out["conr"] = stars_of(p["stars"], PANES["conr"][2:])
    icon1 = icon_back(p, (128, 96), 0.3)
    small = logo_of(p["title"], 56, 1.6)
    icon1.alpha_composite(shadowed(small, 3, 230), ((128 - small.width) // 2, 20))
    out["icon1"] = icon1
    icon2 = icon_back(p, (120, 88), 0.3)
    icon2.alpha_composite(word("LAUNCHER", (112, 40), 24), (4, 12))
    icon2.alpha_composite(stars_of(p["stars"], (70, 28)), (25, 54))
    out["icon2"] = icon2
    return out


def preview_banner(pictures, logo_y, wide):
    screen = Image.new("RGBA", SCREEN, (0, 0, 0, 255))
    for name in ("bg", "logo", "conl", "conr"):
        x, y, w, h = PANES[name]
        if name == "logo":
            y = logo_y
        screen.alpha_composite(pictures[name], (round(SCREEN[0] / 2 + x - w / 2), round(SCREEN[1] / 2 - y - h / 2)))
    if wide:
        screen = screen.resize((811, 456), Image.LANCZOS)
    return screen.convert("RGB")


NOTES = [(329.63, 0.00), (415.30, 0.22), (493.88, 0.44), (659.26, 0.66)]  # E4, G#4, B4, E5: frequency, when
CHORD = [(164.81, 0.95), (329.63, 0.95), (415.30, 0.95), (493.88, 0.95)]


def make_sound(path, notes=NOTES, chord=CHORD):
    """four notes going up and a soft chord, 3.6 s: sine waves with a little of their octave, each fading"""
    rate = 44100
    length = int(rate * 3.6)
    left = [0.0] * length
    right = [0.0] * length
    for k, (freq, start) in enumerate(notes + chord):
        is_chord = k >= len(notes)
        first = int(start * rate)
        decay = 1.6 if is_chord else 2.6
        gain = 0.10 if is_chord else 0.22
        pan = 0.5 if is_chord else 0.3 + 0.13 * k
        for i in range(first, length):
            t = (i - first) / rate
            attack = min(1.0, t / (0.12 if is_chord else 0.008))
            v = gain * attack * math.exp(-t * decay) * (math.sin(2 * math.pi * freq * t) + 0.25 * math.sin(4 * math.pi * freq * t) + 0.08 * math.sin(6 * math.pi * freq * t))
            left[i] += v * (1 - pan)
            right[i] += v * pan
    fade = int(rate * 0.4)
    frames = bytearray()
    for i in range(length):
        f = min(1.0, (length - i) / fade)
        for v in (left[i], right[i]):
            frames += struct.pack("<h", max(-32767, min(32767, round(v * f * 32767 * 1.6))))
    with wave.open(path, "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(bytes(frames))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--menus")
    parser.add_argument("--out", default=".")
    parser.add_argument("--preview", action="store_true")
    parser.add_argument("--sound-only", action="store_true")
    args = parser.parse_args()
    os.makedirs(args.out, exist_ok=True)
    if args.sound_only:
        make_sound(os.path.join(args.out, "sound.wav"))
        print("sound.wav: %d bytes" % os.path.getsize(os.path.join(args.out, "sound.wav")))
        return
    if not args.menus:
        parser.error("--menus is needed for the pictures")
    work = tempfile.mkdtemp(prefix="channel-art-")
    try:
        pictures = make_pictures(load_textures(args.menus, work))
        os.makedirs(args.out, exist_ok=True)
        for name, picture in pictures.items():
            want = PANES[name][2:] if name in PANES else {"icon1": (128, 96), "icon2": (120, 88)}[name]
            assert picture.size == tuple(want), (name, picture.size)
            picture.save(os.path.join(args.out, name + ".png"))
            print("%s.png: %d x %d" % (name, picture.width, picture.height))
        make_sound(os.path.join(args.out, "sound.wav"))
        print("sound.wav: %d bytes" % os.path.getsize(os.path.join(args.out, "sound.wav")))
        if args.preview:
            two = Image.new("RGB", (608 + 811 + 30, 456 * 2 + 10), (40, 40, 44))
            for row, y in enumerate(LOGO_FLOATS):
                two.paste(preview_banner(pictures, y, False), (0, row * 466))
                two.paste(preview_banner(pictures, y, True), (638, row * 466))
            two.save(os.path.join(args.out, "preview_banner.png"))
            icons = Image.new("RGB", (128 * 4 * 2 + 30, 96 * 4), (40, 40, 44))
            icons.paste(pictures["icon1"].convert("RGB").resize((512, 384), Image.NEAREST), (0, 0))
            icons.paste(pictures["icon2"].convert("RGB").resize((128, 96), Image.LANCZOS).resize((512, 384), Image.NEAREST), (542, 0))
            icons.save(os.path.join(args.out, "preview_icons.png"))
    finally:
        shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    main()
