# The launcher's channel (WAD)

A channel for the Wii Menu that starts the launcher from the SD card. The channel itself only holds the forwarder (`../source`), so it never has to be
installed again when the launcher changes. Two WADs are made:

| WAD | what the channel starts with (content 1) |
| --- | --- |
| `... (Wii).wad` | the forwarder itself, with eight instructions in front of it (`dolboot.py`, `pack_channel.ps1 -Direct`); content 2 is not used |
| `... (Wii U).wad` | the 4,800-byte loader that Retro Rewind's Wii U channel has, which puts the forwarder (content 2) in place |

Everything else is the same in both: the title ID, IOS 35, access rights 0, the banner, the forwarder.

There is a channel for each pack: Luminous Redux's is called "Luminous Launcher" and has the title ID `ULUM`, CTGP Classic's is called "CTGP Classic"
(the Wii Menu shows the first 20 letters of a name, and "CTGP Classic Launcher" has 21) and has `UCTC`. The rest of this page is about the first one; the
second is packed the same way, with the pictures in `classic/` and `forwarder-classic.dol`.

The forwarder says on the screen what it is doing (SD card, the launcher's file and its size, "Starting the launcher"), and draws two small marks at the
lower left: one when everything is shut down, one right before it jumps to the launcher. A channel that stops somewhere on a console shows where.

Installing a WAD: with a WAD manager, or (Luminous Redux, launcher 0.13.0 on) from the launcher itself: its settings menu's entry **Wii Menu channel**
installs the WAD for the console it runs on from the card's `wad/LuminousLauncher`, when the launcher was started from the Homebrew Channel
(`../../source/pack_channel.c`; the fork's README says how).

## Where the forwarder is linked, and why the first channels stayed black

The first channels stayed black on a console from the moment Start was pressed (a Wii U, 2026-12-20), and went through to the game in Dolphin. The cause
was the address the forwarder was linked at: `0x81000000`, the usual one for such programs.

- A program's start-up (libogc's `SYS_Init`) starts the sound processor with a few bytes of code, and the place it gives them is `0x81000000`: it saves the
  128 bytes that are there, writes the code, flushes it to memory, and afterwards copies the saved bytes back. That copy stays in the processor's data
  cache. Memory keeps the sound processor's code until the cache happens to write those lines out.
- An older libogc's start code jumps into `SYS_Init` and never comes back (`main` runs on a thread of its own). libogc 3's (3.2.1 here) calls it and
  returns to its own next instructions, which in a program linked at `0x81000000` are at `0x81000078`: inside those 128 bytes. The processor fetches
  instructions from memory, not from its data cache, and what memory has there is the sound processor's code (zeros, at that place). The program stops
  before `main`, with nothing on the screen.
- Dolphin has no data cache unless it is told to (`AccurateCPUCache = True` under `[Core]` in its `Dolphin.ini`). With it, this forwarder linked at
  `0x81000000` stays black and the same source linked at `0x81100000` runs, with the Wii's start and behind the Wii U's loader alike. That is how the
  cause was found and how the fix was checked. On the console, the channel with the forwarder at `0x81100000` then worked (below).

So the forwarder is linked at `0x81100000` (`../Makefile`), and `pack_channel.ps1` refuses a program that lies on `0x81000000..0x8100007F`.
Retro Rewind's own forwarder is linked at `0x81000000` and may be: its start code is the older kind (it ends in a jump into `SYS_Init`).

## Why the Wii's has no loader

The first Wii WAD had the loader of Retro Rewind's Wii channel in front (138,752 bytes, a small libogc program), as custom channels usually do. Reading
it showed a risk (a risk only: it is not what made the first channels black): that loader jumps to the program it has read without shutting anything
down: interrupts on, its `/dev/es` and `/dev/stm` files still open, and one request still waiting in the system software (the reset button's "event
hook"). A program built with an older libogc doesn't mind. libogc 3, which the forwarder is built with, closes every open file when it starts
(`SYS_Init`), also the one with the waiting request, and the memory of that request is the very place its own first requests use. What a console's
system software does then is not known, and it need not be what Dolphin's does.

So the forwarder is the Wii channel's first content itself. A Wii starts that content at `0x3400` with address translation off, whatever the file's
entry says; `dolboot.py` adds a section there that jumps to the forwarder's own start, and libogc 3's start code takes it from that state. Nothing ran
before it in this start of the system software, so nothing is left open.

The Wii U's small loader is another program: it has no libogc in it, opens only `/dev/es` and closes it again before it hands over. It is for a Wii U
only. It counts on a program of the console's own having run before it: its entry is its plain code, which needs address translation to be on already
(what it has at `0x3400` jumps to a place where no code is), and it takes the system software's first "ready" for the answer to its own first
request unless somebody has taken that one before. On a Wii U that is so; on a Wii and in Dolphin it is not, and there it hangs.

## What comes from where

- **The template** is a channel WAD made from the layout that custom channels have used for years, the Virtual Console's Super Nintendo one (textures
  `SnesBG`, `SnesLogo`, `SnesConL`, `SnesConR`, `SnesIcon1`, `SnesIcon2`). Retro Rewind's two channel WADs are such, and they are what these were packed
  from: `RetroRewind.wad` for the Wii, `RetroRewindVWii.wad` for the Wii U (in Retro Rewind's full download). From the template come the WAD's
  certificates, ticket and TMD, the loader, and the banner's layout and animations, untouched but for the places and sizes of the pictures
  (below). None of its pictures, its sound or its program is kept.
  The template is not in this repository.
- **The pictures** (`luminous/`) are made by `make_art_luminous.py`: the pack's logo and stars over the packs' PC launcher's mountains (until 2026-12-24 by
  `make_art.py`, from the pack's menu textures). `tplswap.py` puts each into its texture's own header. **The sound** is made by `make_art.py` too (a few sine notes). CTGP Classic's are made by `make_art_classic.py`: the launcher's
  slate, the menus' bands, the lettering of the pack's boot screen.
- **The banner file** (content 0) is built by `bnrpack.py`: the template's archives with the new pictures, sound and names.
- **The WAD** is unpacked and packed by [Sharpii](https://github.com/mogzol/sharpii) 1.7.3, and signed the homebrew way by `truchasign.py`.

```
python make_art.py --sound-only --out art          (and copy luminous/*.png to art/)
make -C .. PACK=luminous
$luminous = @{ Resize = $true
  Place    = 'banner:SnesBG=0,56 banner:SnesLogo=0,120 banner:SnesConL=0,0 banner:SnesConR=0,-86'
  PaneSize = 'banner:SnesBG=820,348 banner:SnesLogo=292,210 banner:SnesConL=8,8 banner:SnesConR=128,44'
  Wide     = 'banner:SnesBG banner:SnesLogo banner:SnesConL banner:SnesConR' }
.\pack_channel.ps1 -Template RetroRewind.wad     -Art art -Dol ..\forwarder-luminous.dol -Out "Luminous Launcher Channel (Wii).wad"   -Sharpii <folder> @luminous -Direct
.\pack_channel.ps1 -Template RetroRewindVWii.wad -Art art -Dol ..\forwarder-luminous.dol -Out "Luminous Launcher Channel (Wii U).wad" -Sharpii <folder> @luminous
```

The lines in the middle (PowerShell) put Luminous Redux's pictures on one centre line and give them their sizes (since 2026-12-24; the template has them
left and right of the middle). `-Wide` keeps their proportions on a 16:9 screen, which otherwise stretches the whole banner; the background is therefore wider
than a 4:3 screen, which shows its middle. LAUNCHER is part of the logo's picture and moves with it; `conl.png` and `icon2.png` are empty. The animations are the template's. All pictures of the banner together are a little smaller than the template's.

For CTGP Classic: `make_art_classic.py --sound-only` and `classic/*.png`, `make -C .. PACK=classic`, and for `pack_channel.ps1` also `-Title "CTGP Classic" -Id UCTC`.

Since 2026-12-21 CTGP Classic's channel has the banner, icon and sound of the old CTGP-R Classic channel (title `CTRC`) instead, with their own
layouts and animations: `pack_channel.ps1 -Banner <that WAD's 00000000.app> -Title "CTGP Classic" -Id UCTC` (no `-Art`), which takes the three parts over
byte for byte with the new names (`bnrpack.py --from`). That banner file is not in this repository, like the template. `classic/` and
`make_art_classic.py` made the channel's pictures before.

## Two things that go wrong otherwise

- **Sharpii's own archive packer (`U8 -p`) must not build the banner.** It writes each folder's parent entry wrong. Its own unpacker doesn't mind, but
  the Wii Menu never gets past a channel packed that way: a black screen after "Press A", on every start, which on a real console is a Wii Menu that can no
  longer be used. `bnrpack.py --check <a known-good 00000000.app>` shows that the packer here rebuilds a known-good banner file byte for byte.
  `-title` of Sharpii's WAD packer is not used either (it would write the banner file anew); packing a WAD leaves a banner file it is given as it is.
- **The forwarder has to be linked high** (`../Makefile`): it reads the launcher, which is linked where homebrew usually begins, to its place while it
  runs itself, and the Wii U's loader sits low in memory too. But not at `0x81000000` (above).

## Tested, and not

In Dolphin, with the Wii Menu installed in a test profile (the Wii Menu's own code, emulated): the channel's icon in the channel grid, its name, its own
screen with the banner, and Start through to the forwarder's lines, the launcher and the game, for the Wii WAD; and the forwarder's message for a card
without the launcher. The Wii U WAD shows the same icon and banner there. Its loader can't run in Dolphin as it is (above). In a copy for the test, with
three instructions of the loader's own start changed (the jump at `0x3400`, one entry of the memory map it sets, and taking the system software's first
"ready"), it reads the forwarder and starts it, and the launcher and the game come up.

With Dolphin's data cache on (`AccurateCPUCache = True`), started the Wii's way and behind the Wii U's loader: the forwarder's lines and the launcher's
screen come up with the forwarder linked at `0x81100000`, and nothing does with it linked at `0x81000000`. (In that mode the launcher stops at its
controller set-up, also when it is started without any channel, so those runs end at the launcher's screen.)

CTGP Classic's two WADs went through the same tests in Dolphin (2026-12-20): the Wii one from the Wii Menu through to the game, the Wii U one's icon, name
and banner, its loader in the changed copy, and both with the data cache on. **The Wii U one works on that Wii U too** (the same day), **and the Wii one on a
Wii.**

**On a console (2026-12-20, one Wii U, Luminous Redux's):** the first Wii U WAD (the loader, and a forwarder linked at `0x81000000`) installed, showed its banner, and
stayed black from the moment Start was pressed. **The Wii U WAD as it is now works there**: the same loader, the forwarder linked at `0x81100000`. The
launcher also starts on that console from the Homebrew Channel. **Luminous Redux's Wii WAD has not run on a Wii yet** (CTGP Classic's, made the same way, works on one: above). Before installing a channel WAD on a console,
have a way back in case its Wii Menu doesn't like it (Priiloader or BootMii): a channel can't be removed from a Wii Menu that doesn't come up.
