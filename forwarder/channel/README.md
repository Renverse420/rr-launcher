# The launcher's channel (WAD)

A channel for the Wii Menu that starts the launcher from the SD card. The channel itself only holds the forwarder (`../source`), so it never has to be
installed again when the launcher changes. Two WADs are made:

| WAD | what the channel starts with (content 1) | TMD |
| --- | --- | --- |
| `... (Wii).wad` | the forwarder itself, with four instructions in front of it (`dolboot.py`, `pack_channel.ps1 -Direct`); content 2 is not used | access rights 0 |
| `... (Wii U).wad` | the 4,800-byte loader that Retro Rewind's Wii U channel has, which puts the forwarder (content 2) in place | access rights 1 (hardware access: the forwarder turns the wide picture on) |

Everything else is the same in both: title ID `ULUM`, IOS 35, the banner, the forwarder.

The forwarder says on the screen what it is doing (SD card, the launcher's file and its size, "Starting the launcher"), and draws two small marks at the
lower left: one when everything is shut down, one right before it jumps to the launcher. A channel that stops somewhere on a console shows where.

## Why the Wii's has no loader

The first Wii WAD had the loader of Retro Rewind's Wii channel in front (138,752 bytes, a small libogc program), as custom channels usually do. It went
through to the game in Dolphin's emulated Wii Menu and has never been tried on a console. Reading it showed a risk: that loader jumps to the program it
has read without shutting anything down: interrupts on, its `/dev/es` and `/dev/stm` files still open, and one request still waiting in the system
software (the reset button's "event hook"). A program built with an older libogc doesn't mind. libogc 3, which the forwarder is built with, closes every
open file when it starts (`SYS_Init`), also the one with the waiting request, and the memory of that request is the very place its own first requests
use. What a console's system software does then is not known, and it need not be what Dolphin's does.

So the forwarder is the Wii channel's first content itself. A console starts that content at `0x3400` with address translation off, whatever the file's
entry says; `dolboot.py` adds a section there that jumps to the forwarder's own start, and libogc 3's start code takes it from that state. Nothing ran
before it in this start of the system software, so nothing is left open. The Wii U's small loader is another program: it has no libogc in it, opens only
`/dev/es` and closes it again before it hands over.

## What comes from where

- **The template** is a channel WAD made from the layout that custom channels have used for years, the Virtual Console's Super Nintendo one (textures
  `SnesBG`, `SnesLogo`, `SnesConL`, `SnesConR`, `SnesIcon1`, `SnesIcon2`). Retro Rewind's two channel WADs are such, and they are what these were packed
  from: `RetroRewind.wad` for the Wii, `RetroRewindVWii.wad` for the Wii U (in Retro Rewind's full download). From the template come the WAD's
  certificates, ticket and TMD, the loader, and the banner's layout and animations, all untouched. None of its pictures, its sound or its program is kept.
  The template is not in this repository.
- **The pictures** (`luminous/`) are made by `make_art.py` from the pack's own menu textures, in exactly the template's sizes; `tplswap.py` puts each into
  its texture's own header. **The sound** is made by `make_art.py` too (a few sine notes).
- **The banner file** (content 0) is built by `bnrpack.py`: the template's archives with the new pictures, sound and names.
- **The WAD** is unpacked and packed by [Sharpii](https://github.com/mogzol/sharpii) 1.7.3, and signed the homebrew way by `truchasign.py`.

```
python make_art.py --sound-only --out art          (and copy luminous/*.png to art/)
make -C .. PACK=luminous
powershell -File pack_channel.ps1 -Template RetroRewind.wad     -Art art -Dol ..\forwarder-luminous.dol -Out "Luminous Launcher Channel (Wii).wad"   -Sharpii <folder> -Direct
powershell -File pack_channel.ps1 -Template RetroRewindVWii.wad -Art art -Dol ..\forwarder-luminous.dol -Out "Luminous Launcher Channel (Wii U).wad" -Sharpii <folder> -HardwareAccess
```

## Two things that go wrong otherwise

- **Sharpii's own archive packer (`U8 -p`) must not build the banner.** It writes each folder's parent entry wrong. Its own unpacker doesn't mind, but
  the Wii Menu never gets past a channel packed that way: a black screen after "Press A", on every start, which on a real console is a Wii Menu that can no
  longer be used. `bnrpack.py --check <a known-good 00000000.app>` shows that the packer here rebuilds a known-good banner file byte for byte.
  `-title` of Sharpii's WAD packer is not used either (it would write the banner file anew); packing a WAD leaves a banner file it is given as it is.
- **The forwarder has to be linked high** (`0x81000000`, `../Makefile`): it reads the launcher, which is linked where homebrew usually begins, to its
  place while it runs itself, and the Wii U's loader sits low in memory too.

## Tested, and not

In Dolphin, with the Wii Menu installed in a test profile (the Wii Menu's own code, emulated): the channel's icon in the channel grid, its name, its own
screen with the banner, and Start through to the forwarder's lines, the launcher and the game, for the Wii WAD; and the forwarder's message for a card
without the launcher. The Wii U WAD shows the same icon and banner there, but its loader can't run in Dolphin (Retro Rewind's own Wii U WAD doesn't
either: Dolphin starts a channel the Wii's way), so its start is only proven by a Wii U.

**On a console: the first Wii U WAD (the loader, and a forwarder that showed nothing until the launcher was up) installed on a Wii U, showed its banner,
and stayed black from the moment Start was pressed (2026-12-20). The launcher itself starts on that console from the Homebrew Channel. Which step of the
channel stopped is not known: that is what the forwarder's lines and marks are for. The WADs as they are now have not run on a console yet.** Before installing a channel WAD on a console, have a way back in case its Wii Menu doesn't like it
(Priiloader or BootMii): a channel can't be removed from a Wii Menu that doesn't come up.
