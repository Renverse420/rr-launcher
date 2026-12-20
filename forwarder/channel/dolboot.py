"""Makes a program (a DOL built with libogc 3) into one a channel can have as the content it starts with, with no loader in front:

    python dolboot.py <program.dol> <out.dol>

A console starts a channel's first content at 0x3400 with address translation off, whatever the file says its entry is. So the
program gets one more section there: four instructions that jump to its own start, at the address its start has without
translation. libogc 3's start code takes it from there (its first step is to set the processor up from exactly that state);
a program built with an older libogc can't be started this way. The file's entry becomes 0x80003400 too, for whoever reads it.

Why no loader: the loader that channels usually have in front (a small libogc program) starts the next program without closing
what it had opened in the console's system software, and libogc 3 closes all of that when it starts, also a request the system
software is still holding. On a console the channel then stayed black (2026-12-20); Dolphin's system software doesn't mind."""
import struct
import sys

BOOT = 0x80003400
SLOTS = 7  # a DOL's sections for code: 0 to 6


def main():
    source, out = sys.argv[1], sys.argv[2]
    data = bytearray(open(source, "rb").read())
    offsets = list(struct.unpack(">18I", data[0:72]))
    addresses = list(struct.unpack(">18I", data[72:144]))
    sizes = list(struct.unpack(">18I", data[144:216]))
    entry = struct.unpack(">I", data[224:228])[0]
    if entry == BOOT:
        sys.exit("%s starts at 0x%08X already" % (source, BOOT))
    for address, size in zip(addresses, sizes):
        if size and address < BOOT + 0x100 and address + size > BOOT:
            sys.exit("a section of %s lies at 0x%08X, where the start goes" % (source, address))
    free = [i for i in range(SLOTS) if sizes[i] == 0]
    if not free:
        sys.exit("no free code section in %s" % source)
    real = entry & 0x3FFFFFFF  # the same place without address translation
    stub = struct.pack(">4I", 0x3C600000 | real >> 16, 0x60630000 | real & 0xFFFF, 0x7C6903A6, 0x4E800420)  # lis r3; ori r3; mtctr r3; bctr
    stub += bytes(32 - len(stub))
    while len(data) % 32:
        data.append(0)
    slot = free[0]
    offsets[slot], addresses[slot], sizes[slot] = len(data), BOOT, len(stub)
    data += stub
    data[0:72] = struct.pack(">18I", *offsets)
    data[72:144] = struct.pack(">18I", *addresses)
    data[144:216] = struct.pack(">18I", *sizes)
    data[224:228] = struct.pack(">I", BOOT)
    open(out, "wb").write(data)
    print("%s: %d bytes, starts at 0x%08X and goes on at 0x%08X (0x%08X without translation)" % (out, len(data), BOOT, entry, real))


main()
