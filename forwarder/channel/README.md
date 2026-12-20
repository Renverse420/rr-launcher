# The launcher's channel (WAD)

A channel for the Wii Menu that starts the launcher from the SD card. The channel itself only holds the forwarder (`../source`), so it never has to be
installed again when the launcher changes. Two WADs are made, because the small loader that runs first inside a channel is another one for each console:

| WAD | loader (content 1) | TMD |
| --- | --- | --- |
| `... (Wii).wad` | 138,752 bytes, the one Retro Rewind's Wii channel has (it begins the Wii's way: at `0x3400`, without address translation) | access rights 0 |
| `... (Wii U).wad` | 4,800 bytes, the one Retro Rewind's Wii U channel has | access rights 1 (hardware access: the forwarder turns the wide picture on) |

Everything else is the same in both: title ID `ULUM`, IOS 35, the banner, the forwarder.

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
powershell -File pack_channel.ps1 -Template RetroRewind.wad     -Art art -Dol ..\forwarder-luminous.dol -Out "Luminous Launcher Channel (Wii).wad"   -Sharpii <folder>
powershell -File pack_channel.ps1 -Template RetroRewindVWii.wad -Art art -Dol ..\forwarder-luminous.dol -Out "Luminous Launcher Channel (Wii U).wad" -Sharpii <folder> -HardwareAccess
```

## Two things that go wrong otherwise

- **Sharpii's own archive packer (`U8 -p`) must not build the banner.** It writes each folder's parent entry wrong. Its own unpacker doesn't mind, but
  the Wii Menu never gets past a channel packed that way: a black screen after "Press A", on every start, which on a real console is a Wii Menu that can no
  longer be used. `bnrpack.py --check <a known-good 00000000.app>` shows that the packer here rebuilds a known-good banner file byte for byte.
  `-title` of Sharpii's WAD packer is not used either (it would write the banner file anew); packing a WAD leaves a banner file it is given as it is.
- **The forwarder has to be linked high** (`0x81000000`, `../Makefile`): both loaders sit low in memory and would overwrite a program linked where
  homebrew usually begins while they put it in place.

## Tested, and not

In Dolphin, with the Wii Menu installed in a test profile (the Wii Menu's own code, emulated): the channel's icon in the channel grid, its name, its own
screen with the banner, and Start through to the launcher and the game, for the Wii WAD. The Wii U WAD shows the same icon and banner there, but its
loader can't run in Dolphin (Retro Rewind's own Wii U WAD doesn't either: Dolphin starts a channel the Wii's way), so its start is only proven by a Wii U.

**Nothing here has run on a real console yet.** Before installing a channel WAD on a console, have a way back in case its Wii Menu doesn't like it
(Priiloader or BootMii): a channel can't be removed from a Wii Menu that doesn't come up.
