"""Makes a program (a DOL built with libogc 3) into one a channel can have as the content it starts with, with no loader in front:

    python dolboot.py <program.dol> <out.dol>

A Wii starts a channel's first content at 0x3400 with address translation off, whatever the file says its entry is. So the
program gets one more section there: eight instructions that jump to its own start, and the file's entry becomes 0x80003400.
libogc 3's start code takes it from there (its first step is to set the processor up, from whatever state it is in); a program
built with an older libogc can't be started this way.

The jump goes to the start's address without translation when translation is off, and to the address the program is linked at
when it is on. The second is for a Wii U, which seems to start a channel at the file's entry with translation on: the small
loader that Wii U channels have in front is made for exactly that (its entry is its plain code, and what it has at 0x3400
could not run). Nobody has tried a channel without that loader on a Wii U.

Why no loader on a Wii: the loader that channels usually have in front there (a small libogc program) starts the next program
without closing what it had opened in the console's system software, and libogc 3 closes all of that when it starts, also a
request the system software is still holding. Dolphin's system software doesn't mind; whether a console's does is not known.
With no loader the question doesn't come up."""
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
    if real | 0x80000000 != entry:
        sys.exit("%s starts at 0x%08X: not an address this start can jump to both ways" % (source, entry))
    stub = struct.pack(
        ">8I",
        0x7C6000A6,  # mfmsr r3
        0x70630020,  # andi. r3, r3, 0x20   is address translation on (for instructions)?
        0x3C600000 | real >> 16,  # lis r3
        0x60630000 | real & 0xFFFF,  # ori r3, r3
        0x41820008,  # beq +8               off: the address as it is
        0x64638000,  # oris r3, r3, 0x8000  on: the address the program is linked at
        0x7C6903A6,  # mtctr r3
        0x4E800420,  # bctr
    )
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
    print("%s: %d bytes, starts at 0x%08X and goes on at 0x%08X (0x%08X when address translation is off)" % (out, len(data), BOOT, entry, real))


main()
