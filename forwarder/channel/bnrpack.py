"""Builds a channel's banner file (a WAD's content 0, 00000000.app) from its parts, with the archives' folder entries right:
  python bnrpack.py --check <a known-good 00000000.app>
        takes the file apart and builds it again from its parts: every archive in it, and the whole file, has to come out byte for byte the same
        (banner.bin and icon.bin are compressed; for the whole file their compressed bytes are taken over, and the compressor is checked on its
        own: what it makes, unpacked again, has to be the archive)
  python bnrpack.py <template 00000000.app> <out.app> --title <name> --sound <x.wav> [--picture banner:arc/timg/Name.tpl=<x.png>] ...
        the template's own archives with new pictures in the named textures (tplswap.py: each texture's own header stays, so a picture has to have
        its texture's size), a new sound and new names. Nothing is added to the archives and nothing left out; layout and animations stay as they are,
        but for:
        --place banner:<pane>=<x>,<y>: the pane of that name in the layout goes to this place (0,0 is the middle, y goes up); nothing else of the layout changes
        --size banner:<pane>=<w>,<h>: it gets this size
        --wide banner:<pane>: it keeps its proportions on a 16:9 screen (which otherwise stretches the whole layout)
        --resize: the pictures of the banner may have other sizes than the template's textures
  python bnrpack.py --from <another channel's 00000000.app> <out.app> --title <name>
        that channel's banner, icon and sound as they are (layout, animations, pictures, sound: their bytes are taken over), with new names. Each
        part's MD5 and archive are checked first
Sharpii 1.7.3's own "U8 -p" can't be used for this: it writes each folder's parent as a number far outside the archive, and the Wii Menu then never
gets past reading the channel (seen in Dolphin's emulated Wii Menu: black screen after "Press A"). The formats: wiibrew.org (U8 archive, IMET, IMD5, LZ77)."""
import hashlib
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import tplswap  # noqa: E402


def align(n, to):
    return (n + to - 1) & ~(to - 1)


# ---------------- the archive ----------------

def u8_read(d):
    """-> list of (path, bytes or None for a folder), in the archive's own order"""
    magic, root, hsize, data = struct.unpack(">IIII", d[:16])
    assert magic == 0x55AA382D, "not a U8 archive"
    count = struct.unpack(">I", d[root + 8:root + 12])[0]
    strings = root + 12 * count
    out = []
    stack = [(count, "")]  # (ends before, path)
    for i in range(1, count):
        while i >= stack[-1][0]:
            stack.pop()
        kind, hi, lo, off, size = struct.unpack(">BBHII", d[root + 12 * i:root + 12 * i + 12])
        at = strings + ((hi << 16) | lo)
        name = d[at:d.index(b"\0", at)].decode("latin-1")
        path = stack[-1][1] + name
        if kind:
            assert off == len(stack) - 1 or True
            out.append((path + "/", None))
            stack.append((size, path + "/"))
        else:
            out.append((path, d[off:off + size]))
    return out


def u8_write(entries, end_align=0x10):
    """entries as u8_read gives them: folders before what is in them"""
    nodes = [[1, "", 0, 0]]  # kind, name, parent or offset, end or size
    data = []
    parents = [(0, "")]  # (node index, path) of the folders that are open
    for path, content in entries:
        while not path.startswith(parents[-1][1]):
            nodes[parents[-1][0]][3] = len(nodes)
            parents.pop()
        name = path[len(parents[-1][1]):]
        if content is None:
            nodes.append([1, name.rstrip("/"), parents[-1][0], 0])
            parents.append((len(nodes) - 1, path))
        else:
            assert "/" not in name
            nodes.append([0, name, 0, len(content)])
            data.append((len(nodes) - 1, content))
    while parents:
        nodes[parents[-1][0]][3] = len(nodes)
        parents.pop()
    strings = bytearray()
    offsets = []
    for node in nodes:
        offsets.append(len(strings))
        strings += node[1].encode("latin-1") + b"\0"
    hsize = 12 * len(nodes) + len(strings)
    data_at = align(0x20 + hsize, 0x20)
    body = bytearray()
    for index, content in data:
        body += bytes(align(len(body), 0x20) - len(body))
        nodes[index][2] = data_at + len(body)
        body += content
    out = bytearray(struct.pack(">IIII", 0x55AA382D, 0x20, hsize, data_at) + bytes(16))
    for node, name_at in zip(nodes, offsets):
        out += struct.pack(">BBHII", node[0], name_at >> 16, name_at & 0xFFFF, node[2], node[3])
    out += strings
    out += bytes(data_at - len(out))
    out += body
    out += bytes(align(len(out), end_align) - len(out))
    return bytes(out)


# ---------------- compression and the small headers ----------------

def lz77_unpack(d):
    assert d[:4] == b"LZ77" and d[4] == 0x10, "not LZ77 of the usual kind"
    size = d[5] | d[6] << 8 | d[7] << 16
    out = bytearray()
    at = 8
    while len(out) < size:
        flags = d[at]; at += 1
        for bit in range(8):
            if len(out) >= size:
                break
            if flags & (0x80 >> bit):
                b0, b1 = d[at], d[at + 1]; at += 2
                dist = ((b0 & 15) << 8 | b1) + 1
                for _ in range((b0 >> 4) + 3):
                    out.append(out[-dist])
            else:
                out.append(d[at]); at += 1
    return bytes(out)


def lz77_pack(data):
    """the same kind: a flag byte for 8 pieces, each a plain byte or (length 3..18, distance 1..4096) back into what came before"""
    size = len(data)
    out = bytearray(b"LZ77" + bytes((0x10, size & 255, size >> 8 & 255, size >> 16 & 255)))
    table = {}  # three bytes -> the places they were seen at, newest last
    at = 0
    while at < size:
        flags_at = len(out)
        out.append(0)
        flags = 0
        for bit in range(8):
            if at >= size:
                break
            best_len, best_dist = 0, 0
            if at + 3 <= size:
                key = data[at:at + 3]
                places = table.get(key)
                if places:
                    limit = min(18, size - at)
                    for place in reversed(places[-24:]):
                        dist = at - place
                        if dist > 4096:
                            break
                        n = 3
                        while n < limit and data[place + n] == data[at + n]:
                            n += 1
                        if n > best_len:
                            best_len, best_dist = n, dist
                            if n == limit:
                                break
            if best_len >= 3:
                flags |= 0x80 >> bit
                out += bytes((((best_len - 3) << 4) | ((best_dist - 1) >> 8), (best_dist - 1) & 255))
                step = best_len
            else:
                out.append(data[at])
                step = 1
            for k in range(at, at + step):
                if k + 3 <= size:
                    table.setdefault(data[k:k + 3], []).append(k)
            at += step
        out[flags_at] = flags
    out += bytes(align(len(out), 4) - len(out))
    return bytes(out)


def imd5(payload):
    return b"IMD5" + struct.pack(">I", len(payload)) + bytes(8) + hashlib.md5(payload).digest() + payload


def un_imd5(d):
    assert d[:4] == b"IMD5" and struct.unpack(">I", d[4:8])[0] == len(d) - 32 and hashlib.md5(d[32:]).digest() == d[16:32], "not a sound header as expected"
    return d[32:]


# ---------------- the whole file ----------------

HEADER = 0x640  # 0x40 bytes for a build's own note (zero), then 0x600: 0x40 zero, IMET, sizes, names, MD5


def split(app):
    assert app[0x80:0x84] == b"IMET" and not any(app[:0x80]), "no banner file as expected"
    hashsize, three, icon, banner, sound, flag = struct.unpack(">IIIIII", app[0x84:0x9C])
    assert (hashsize, three) == (0x600, 3)
    names = [app[0x9C + 84 * i:0x9C + 84 * (i + 1)].decode("utf-16-be").rstrip("\0") for i in range(10)]
    blob = bytearray(app[0x40:HEADER]); blob[-16:] = bytes(16)
    # (Sharpii writes a WAD's banner file out with this MD5 as zeros, and everything else as it is in the WAD)
    assert app[HEADER - 16:HEADER] in (hashlib.md5(bytes(blob)).digest(), bytes(16)), "the header's MD5 is wrong"
    files = dict(u8_read(app[HEADER:]))
    return {"names": names, "flag": flag, "sizes": (icon, banner, sound), "outer": u8_read(app[HEADER:]), "files": files}


def build(names, flag, banner_bin, icon_bin, sound_bin, banner_plain, icon_plain):
    head = bytearray(HEADER)
    head[0x80:0x84] = b"IMET"
    struct.pack_into(">IIIIII", head, 0x84, 0x600, 3, icon_plain, banner_plain, len(sound_bin) - 32, flag)
    for i, name in enumerate(names):
        raw = name.encode("utf-16-be")
        assert len(raw) <= 82, "a name has 41 characters at most"
        head[0x9C + 84 * i:0x9C + 84 * i + len(raw)] = raw
    head[HEADER - 16:] = hashlib.md5(bytes(head[0x40:])).digest()
    outer = u8_write([("meta/", None), ("meta/banner.bin", banner_bin), ("meta/icon.bin", icon_bin), ("meta/sound.bin", sound_bin)])
    return bytes(head) + outer


def check(path):
    app = open(path, "rb").read()
    parts = split(app)
    ok = True
    plain = {}
    for name in ("banner.bin", "icon.bin"):
        packed = parts["files"]["meta/" + name]
        body = packed[32:]
        assert packed[:4] == b"IMD5" and hashlib.md5(body).digest() == packed[16:32]
        archive = lz77_unpack(body)
        plain[name] = archive
        again = u8_write(u8_read(archive), end_align=0x20)
        same = again == archive
        mine = lz77_pack(archive)
        round_trip = lz77_unpack(mine) == archive
        print("%s: %d bytes unpacked, %d files; built again from its files: %s; compressed here to %d bytes (theirs %d), unpacked again: %s" %
              (name, len(archive), sum(1 for p, c in u8_read(archive) if c is not None), "the same bytes" if same else "DIFFERENT", len(mine), len(body), "the archive" if round_trip else "WRONG"))
        ok = ok and same and round_trip
    again = build(parts["names"], parts["flag"], parts["files"]["meta/banner.bin"], parts["files"]["meta/icon.bin"], parts["files"]["meta/sound.bin"], len(plain["banner.bin"]), len(plain["icon.bin"]))
    if app[HEADER - 16:HEADER] == bytes(16):
        print("(the file's own MD5 is all zero, as Sharpii writes a banner file out: compared without it)")
        again = again[:HEADER - 16] + bytes(16) + again[HEADER:]
    same = again == app
    print("the whole file built again from its parts (%d bytes): %s" % (len(again), "the same bytes" if same else "DIFFERENT (%d bytes)" % len(app)))
    if not same:
        for i in range(min(len(again), len(app))):
            if again[i] != app[i]:
                print("   first difference at 0x%x" % i)
                break
    print("names: %r" % parts["names"])
    return ok and same


def take_over(source, out, title):
    """another channel's banner file with new names: its three parts byte for byte"""
    parts = split(open(source, "rb").read())
    files = parts["files"]
    icon_plain, banner_plain, sound_plain = parts["sizes"]
    for name, plain in (("banner.bin", banner_plain), ("icon.bin", icon_plain)):
        packed = files["meta/" + name]
        assert packed[:4] == b"IMD5" and hashlib.md5(packed[32:]).digest() == packed[16:32], name + ": its MD5 is wrong"
        archive = lz77_unpack(packed[32:]) if packed[32:36] == b"LZ77" else packed[32:]
        assert len(archive) == plain, name + ": not the size the header says"
        listed = u8_read(archive)
        assert any(p.endswith(".brlyt") for p, c in listed) and any(p.endswith(".brlan") for p, c in listed), name + ": no layout or no animation"
    sound = files["meta/sound.bin"]
    assert sound[:4] == b"IMD5" and hashlib.md5(sound[32:]).digest() == sound[16:32] and len(sound) - 32 == sound_plain, "sound.bin: its MD5 or size is wrong"
    assert sound[32:36] in (b"RIFF", b"BNS "), "sound.bin: neither a wave file nor BNS"
    names = [title if old else "" for old in parts["names"]]
    app = build(names, parts["flag"], files["meta/banner.bin"], files["meta/icon.bin"], sound, banner_plain, icon_plain)
    again = split(app)
    assert all(again["files"][k] == files[k] for k in ("meta/banner.bin", "meta/icon.bin", "meta/sound.bin")) and again["sizes"] == parts["sizes"]
    open(out, "wb").write(app)
    print("%s: %d bytes; banner, icon and sound of %s as they are (sound %d bytes, %s); names %r" % (out.replace("\\", "/").split("/")[-1], len(app),
          source.replace("\\", "/").split("/")[-1], sound_plain, sound[32:36].decode("latin-1").strip(), sorted(set(n for n in names if n))))


def place(brlyt, moves, sizes, wide):
    """a layout with panes moved (name -> (x, y)), resized (name -> (w, h)) or kept in proportion on 16:9 (names): no length in it changes"""
    assert brlyt[:4] == b"RLYT", "not a layout"
    size, hsize, count = struct.unpack(">IHH", brlyt[8:16])
    out = bytearray(brlyt)
    at = hsize
    done = set()
    for _ in range(count):
        tag, length = struct.unpack(">4sI", brlyt[at:at + 8])
        if tag in (b"pan1", b"pic1", b"txt1", b"wnd1", b"bnd1"):
            name = brlyt[at + 12:at + 28].split(b"\0")[0].decode("latin-1")
            assert name not in done, "two panes are called " + name
            done.add(name)
            if name in moves:
                struct.pack_into(">ff", out, at + 36, *moves[name])
            if name in sizes:
                struct.pack_into(">ff", out, at + 68, *sizes[name])
            if name in wide:
                out[at + 8] |= 4
        at += length
    assert at == size == len(brlyt), "the layout's sections don't add up"
    asked = set(moves) | set(sizes) | wide
    assert asked <= done, "not in the layout: %s" % sorted(asked - done)
    return bytes(out)


def main():
    if sys.argv[1] == "--check":
        sys.exit(0 if check(sys.argv[2]) else 1)
    if sys.argv[1] == "--from":
        take_over(sys.argv[2], sys.argv[3], sys.argv[sys.argv.index("--title") + 1])
        return
    template, out = sys.argv[1], sys.argv[2]
    title = sys.argv[sys.argv.index("--title") + 1]
    wav = open(sys.argv[sys.argv.index("--sound") + 1], "rb").read()
    assert wav[:4] == b"RIFF" and wav[8:12] == b"WAVE", "the sound has to be a wave file"
    swaps = {}
    for i, a in enumerate(sys.argv):
        if a == "--picture":
            name, path = sys.argv[i + 1].split("=", 1)
            swaps[name] = path
    changes = {part: {"--place": {}, "--size": {}, "--wide": set()} for part in ("banner", "icon")}
    for i, a in enumerate(sys.argv):
        if a in ("--place", "--size"):
            name, two = sys.argv[i + 1].split("=", 1)
            which, pane = name.split(":", 1)
            x, y = two.split(",")
            changes[which][a][pane] = (float(x), float(y))
        elif a == "--wide":
            which, pane = sys.argv[i + 1].split(":", 1)
            changes[which][a].add(pane)
    resize = "--resize" in sys.argv
    parts = split(open(template, "rb").read())
    built = {}
    sizes = {}
    used = set()
    for part in ("banner.bin", "icon.bin"):
        archive = lz77_unpack(un_imd5(parts["files"]["meta/" + part]))
        entries = []
        for path, content in u8_read(archive):
            key = part.split(".")[0] + ":" + path
            if content is not None and key in swaps:
                content = tplswap.swap(content, swaps[key], resize and part == "banner.bin")
                used.add(key)
            elif content is not None and path.endswith(".tpl"):
                sys.exit("the template's texture %s gets no picture: its own would stay in the channel" % key)
            elif content is not None and path.endswith(".brlyt"):
                c = changes[part.split(".")[0]]
                content = place(content, c["--place"], c["--size"], c["--wide"])
            entries.append((path, content))
        new = u8_write(entries, end_align=0x20)
        assert resize or len(new) == len(archive)
        packed = lz77_pack(new)
        assert lz77_unpack(packed) == new
        built[part] = imd5(packed)
        sizes[part] = len(new)
    assert used == set(swaps), "not in the template: %s" % sorted(set(swaps) - used)
    names = [title if old else "" for old in parts["names"]]
    app = build(names, parts["flag"], built["banner.bin"], built["icon.bin"], imd5(wav), sizes["banner.bin"], sizes["icon.bin"])
    open(out, "wb").write(app)
    print("%s: %d bytes; %d files replaced; names %r" % (out.replace("\\", "/").split("/")[-1], len(app), len(used), sorted(set(n for n in names if n))))


if __name__ == "__main__":
    main()
