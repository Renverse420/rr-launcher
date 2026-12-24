"""A template's texture with another picture in it: python tplswap.py <template.tpl> <picture.png> <out.tpl>     (or: tplswap.py --check <template.tpl>)
The template's own header is kept byte for byte (one image, RGBA8); only the pixels behind it are new, so the picture has to have exactly the template's size.
--check: the template's pixels are decoded and encoded again, which has to give the template's own bytes (it shows that the format is understood)."""
import struct
import sys

from PIL import Image


def header(d):
    magic, count, table = struct.unpack(">III", d[:12])
    assert magic == 0x0020AF30 and count == 1, "not a TPL with one image"
    image_at, palette_at = struct.unpack(">II", d[table:table + 8])
    height, width, fmt, data_at = struct.unpack(">HHII", d[image_at:image_at + 12])
    assert fmt == 6 and palette_at == 0, "not RGBA8"
    return width, height, data_at


def encode(im):
    w, h = im.size
    px = im.load()
    out = bytearray()
    for by in range(0, h, 4):
        for bx in range(0, w, 4):
            ar = bytearray(); gb = bytearray()
            for y in range(by, by + 4):
                for x in range(bx, bx + 4):
                    r, g, b, a = px[min(x, w - 1), min(y, h - 1)] if x < w and y < h else (0, 0, 0, 0)
                    ar += bytes((a, r)); gb += bytes((g, b))
            out += ar + gb
    return bytes(out)


def decode(d, w, h, at):
    im = Image.new("RGBA", (w, h))
    px = im.load()
    for by in range(0, h, 4):
        for bx in range(0, w, 4):
            block = d[at:at + 64]; at += 64
            for i in range(16):
                x, y = bx + i % 4, by + i // 4
                if x < w and y < h:
                    px[x, y] = (block[2 * i + 1], block[32 + 2 * i], block[33 + 2 * i], block[2 * i])
    return im


def swap(template, picture_path, resize=False):
    """the template texture's bytes with the picture's pixels behind its own header. resize: the picture may have another size, which goes into the header"""
    w, h, at = header(template)
    im = Image.open(picture_path).convert("RGBA")
    if resize:
        image_at = struct.unpack(">I", template[struct.unpack(">I", template[8:12])[0]:][:4])[0]
        return template[:image_at] + struct.pack(">HH", im.height, im.width) + template[image_at + 4:at] + encode(im)
    assert im.size == (w, h), "%s is %d x %d, the template's texture %d x %d" % ((picture_path,) + im.size + (w, h))
    data = encode(im)
    assert len(data) == len(template) - at, (len(data), len(template) - at)
    return template[:at] + data


def main():
    if sys.argv[1] == "--check":
        d = open(sys.argv[2], "rb").read()
        w, h, at = header(d)
        im = decode(d, w, h, at)
        again = encode(im)
        same = sum(1 for i in range(len(again)) if again[i] == d[at + i])
        print("%s: %d x %d, data at 0x%x, %d bytes; encoded again: %d of %d bytes the same%s" %
              (sys.argv[2].replace("\\", "/").split("/")[-1], w, h, at, len(d) - at, same, len(again), "" if len(again) == len(d) - at else " (LENGTH %d)" % len(again)))
        if len(sys.argv) > 3:
            im.save(sys.argv[3])
    else:
        out = swap(open(sys.argv[1], "rb").read(), sys.argv[2])
        open(sys.argv[3], "wb").write(out)
        print("%s: %d bytes" % (sys.argv[3].replace("\\", "/").split("/")[-1], len(out)))


if __name__ == "__main__":
    main()
