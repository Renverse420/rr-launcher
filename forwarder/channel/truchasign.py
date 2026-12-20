"""Makes a WAD's ticket and TMD pass a console's signature check the way homebrew WADs do: python truchasign.py <x.wad>
The signatures stay all zero (nobody outside Nintendo can make real ones). An old system software compared the signed part's hash as text, so a hash
that begins with a zero byte equals the zero signature's: two unused bytes of each (the ticket's at 0x1F2, the TMD's at 0x1E2) are counted up until the
SHA-1 from 0x140 to the end begins with 00. Sharpii's own -f makes the hash of the whole blob begin with 00, which no console looks at. No key is involved."""
import hashlib
import struct
import sys


def align(n, to=0x40):
    return (n + to - 1) & ~(to - 1)


path = sys.argv[1]
d = bytearray(open(path, "rb").read())
hsize, wtype, certs, _r, tik, tmd, dsize, footer = struct.unpack(">IIIIIIII", d[:0x20])
tik_at = align(hsize) + align(certs)
tmd_at = align(tik_at + tik)
for name, at, size, filler in (("ticket", tik_at, tik, 0x1F2), ("TMD", tmd_at, tmd, 0x1E2)):
    blob = d[at:at + size]
    assert not any(blob[4:0x104]), "%s: the signature is not all zero" % name
    if name == "ticket" and blob[0x1F1] not in (0, 1, 2):
        # which of the console's keys unlocks the title's key: 0, the ordinary one, is what the packing tool used. Its template had another number
        # here (a tool once counted this byte up for its signature); consoles take anything but 1 and 2 for 0, and here it is made to say so
        print("   ticket: the key number was %d, now 0" % blob[0x1F1])
        blob[0x1F1] = 0
    for n in range(0x10000):
        blob[filler:filler + 2] = struct.pack(">H", n)
        if hashlib.sha1(bytes(blob[0x140:])).digest()[0] == 0:
            break
    else:
        sys.exit("%s: no filler found" % name)
    d[at:at + size] = blob
    print("   %s: filler %04x, the signed part's SHA-1 begins with %s" % (name, n, hashlib.sha1(bytes(blob[0x140:])).hexdigest()[:6]))
open(path, "wb").write(d)
