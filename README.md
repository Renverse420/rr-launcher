# Luminous and Classic Wii Launcher

The launcher for Wii, Wii U and Dolphin that starts Luminous Redux and CTGP Classic: [what it does, with pictures](#other-pulsar-packs-this-fork). It is a fork of the Retro Rewind Team's [Retro Rewind Launcher](https://github.com/Retro-Rewind-Team/rr-launcher), whose own description comes first:

This is an experimental channel for Wii, Wii U and Dolphin to launch and manage the Retro Rewind Mario Kart Wii distribution. \
The channel aims to provide three main features:

- Stable and performant patching and loading of Retro Rewind.
- Functionality to update Retro Rewind, and (optionally) automatically check for updates.
- Provide basic configuration including language and "My Stuff" (for custom assets).

The channel makes use of a simple text-based interface enclosed in a decorative banner.
This is a stylistic choice intended to keep the dependency stack lightweight and the launcher itself performant.
This style is heavily influenced by existing similar designs such as [YAWM ModWii Edition](https://github.com/modmii/YAWM-ModMii-Edition).


## Other Pulsar packs (this fork)

This fork can also be built for a Pulsar pack other than Retro Rewind, chosen at build time: `make PACK=luminous` (Luminous Redux) or `make PACK=classic` (CTGP Classic). Without `PACK` it builds the Retro Rewind launcher as upstream has it. It is not a product of the Retro Rewind Team; please don't bring problems with it to them.

The launcher opens with its menu and waits: start the pack, pick the save folder, install its channel, or leave.

| Luminous Redux | CTGP Classic |
| :---: | :---: |
| ![The menu, Luminous Redux](assets/pulsar-packs/menu-luminous.jpg) | ![The menu, CTGP Classic](assets/pulsar-packs/menu-classic.jpg) |
| ![Picking the save folder, Luminous Redux](assets/pulsar-packs/save-folder-luminous.jpg) | ![Picking the save folder, CTGP Classic](assets/pulsar-packs/save-folder-classic.jpg) |

A beta that the game has downloaded is installed into the pack's folder at the next start:

| Luminous Redux | CTGP Classic |
| :---: | :---: |
| ![Installing a beta, Luminous Redux](assets/pulsar-packs/install-luminous.jpg) | ![Installing a beta, CTGP Classic](assets/pulsar-packs/install-classic.jpg) |

Its own channel for the Wii Menu, of a Wii or a Wii U, is installed from its menu:

| Luminous Redux | CTGP Classic |
| :---: | :---: |
| ![Installing the channel, Luminous Redux](assets/pulsar-packs/channel-question-luminous.jpg) | ![Installing the channel, CTGP Classic](assets/pulsar-packs/channel-question-classic.jpg) |
| ![The channel on the Wii Menu, Luminous Redux](assets/pulsar-packs/channel-luminous-grid.jpg) | ![The channel on the Wii Menu, CTGP Classic](assets/pulsar-packs/channel-classic-grid.jpg) |
| ![The channel's banner, Luminous Redux](assets/pulsar-packs/channel-luminous-banner.jpg) | ![The channel's banner, CTGP Classic](assets/pulsar-packs/channel-classic-banner.jpg) |

Changes to the original (2026-12-22), all behind `RRC_PACK_PULSAR` or a pack's own files unless noted:

- `packs/<pack>.h` is included in front of every source file and names the pack's folder, its Riivolution XML, the XML option that starts it, the launcher's own folder and its texts. `packs/<pack>.mk` and `packs/<pack>/` hold the release's folder names, the banner, and the Homebrew Channel's icon and `meta.xml`. A new pack needs those files and nothing else.
- The pack's folder and XML are the ones Riivolution uses (`sd:/riivolution/<pack>.xml`), so one SD card works with both.
- The XML has one option whose choices each start the pack with another save folder (`<savegame external="...">`). The settings menu offers them (`source/pack_settings.c`), and the launcher hands the chosen folder to the game in a small block at `0x817fffc0` (`shared/packblock.h`). The game reads and writes its save file there itself, as Retro Rewind's code does for its own folder.
- No updater, no network: such a pack's game downloads its updates itself. `curl`, `mbedtls`, `libzip` and `libwiisocket` are not linked.
- The launcher refuses a pack whose `Binaries/Version.txt` is older than the first one that knows the launcher (`RRC_PACK_MIN_VERSION`), with a way past it.
- A `Loader.pul` in the launcher's own folder is used in place of the pack's (a pack can bring one that finds its downloaded updates on the SD card without Riivolution).
- The game can restart itself through the launcher (0.9.1): the block names the launcher's own `boot.dol` on the card, the game loads and starts it in its own place after leaving a note (`RRC_PACK_RESTART_NOTE`), and the launcher then starts the game again at once, without its menu, and tells it so (`RRC_PACK_FLAG_RESTARTED`).
- What the game has downloaded is installed (0.10.0). A pack that names its update folder (`RRC_PACK_UPDATE_DIR` in `packs/<pack>.h`) gets `source/pack_install.c`: its game, when started by a launcher that says it can (`RRC_PACK_FEATURE_INSTALL` in the block's `features`), leaves an install list next to the files it downloaded (`shared/packinstall.h`), and the launcher puts them into the pack's folder before it reads anything of the pack. Every stored file is checked against its SHA-256 first (`source/sha256.c`); the files are moved, not copied; the old ones are kept until the new beta has reached its main menu; a cut at any point is finished at the next start, also one in the middle of a rename; a beta that doesn't start in three tries is undone, and the game is told. `RRC_PACK_INSTALL_KEEP` names a folder inside the pack's that is never written to (the player's own files).
- The block's two reserved words are `features` and `launcher_version` now; its version is still 1, so a game that only knows 0.9.1's block works as before.
- The restart note alone no longer says that the game restarted itself: a note with something in it promises the argument `restart` (`RRC_PACK_RESTART_ARGUMENT`), which the game passes the way the Homebrew Channel passes arguments. A note that a failed restart left behind is then not taken for a restart. An empty note counts as before (games from before that).
- In pack mode the progress line is a drawn bar (`rrc_gui_draw_bar`).
- The launcher replaces its own files too (0.11.0, `RRC_PACK_FEATURE_SELF`). An install list may name the launcher's program, its runtime-ext files and whatever else lies right in its two folders (`RRC_INSTALL_OP_LAUNCHER`; never the files it writes itself). They go into place after the pack's files, the program last, so that a start after a cut is always a program that finds the rest and goes on. The running program then reads the card's program and starts it in its own place (`rrc_loader_start_launcher`, with the argument `again`, which keeps that start from being counted as a new one), because the files it would load next are the new version's. An install that is undone puts the old launcher back the same way, in the opposite order, and starts it. One moment is not covered: the program's file is replaced by two renames, one right after the other, and a cut exactly between them leaves the card without it. A `boot.dol` of the launcher put there by hand, the old or the new one, goes on from the markers. (With the rest of another version's files next to it the launcher refuses to start the game, and after three such starts it puts the old launcher and the old pack back.)
- The screen (0.11.0): the banner is decoded once and kept; a console set to 16:9 gets a picture that was drawn wider and squeezed (`RRC_PACK_BANNER_WIDE`); a pack can bring its own two pictures on the card (`RRC_PACK_LOOK_DIR`: `banner4_3.png` and `banner16_9.png`, 640 pixels wide, at most 576 high), which are then used in place of the built-in ones and can change with the pack. The settings menu marks the chosen row with a bar. `packs/luminous/make_banner.py` makes Luminous Redux's pictures from the pack's own menu textures.
- A pack can have its whole screen drawn in place of the console (0.11.0, `RRC_PACK_UI` in `packs/<pack>.h`: CTGP Classic, and since 0.12.0 Luminous Redux): `source/ui.c` puts menu rows, windows and a bar together in memory, on top of the pack's picture, and copies them to the screen in one go. The launcher's texts are the same ones; `ui.c` joins the console's short lines again and breaks them to fit its windows. The menu stores a changed save folder when it is left. Places are those of a 4:3 screen; for a console set to 16:9 there is more room at the sides, and for a 50 Hz screen the picture is stretched to its lines. An exception's registers still go to the console. The letters are `assets/ui_font/ui_font.bin`, made by `make_font.py` from the font M PLUS Rounded 1c (SIL Open Font License 1.1: `OFL.txt`, in a release `FONT_LICENSE.txt`). The colours can be set in `packs/<pack>.h`. `packs/classic/make_screen.py` makes CTGP Classic's two pictures from the pack's own menu textures.
- The drawn screen has a second look (0.12.0, `RRC_UI_LINES`), for a pack whose own menus are black with thin light lines, as Luminous Redux's are: an entry or a button is a black box with a line around it, a window is a dark frame around a chequered inside with its buttons under it, the bar is a box, what the chosen entry does stands at the right above the picture's lower line, as in the game's menus, and the versions under that line. What has to be read keeps clear of the outermost lines, which an old TV does not show. A pack that had other pictures on the card for an older launcher names new files for the new look (`RRC_PACK_LOOK_NARROW`, `RRC_PACK_LOOK_WIDE`): Luminous Redux's are `screen4_3.png` and `screen16_9.png`, and its `banner4_3.png` and `banner16_9.png` stay for a card that still has launcher 0.11.0. The bar's colour can go around the colour wheel (`RRC_UI_BAR_HUES`). CTGP Classic's screens are the same as before, pixel for pixel.
- Errors in a window (0.12.0, `RRC_PACK_UI`): a title, then what the error is and what the launcher says about it as one text (`rrc_result_describe`), where the console had "Error:" and "Additional info:" lines.
- The build notices a changed picture or font (`incbin.o` depends on them in the `Makefile`): before, a changed picture stayed out of the next build until `incbin.S` was touched.
- `forwarder/` is a small program of its own for a channel on the Wii Menu: it starts the launcher's `boot.dol` from the SD card (`make -C forwarder PACK=luminous`). It needs the SD card with the launcher; without it, it says so and goes back to the Wii Menu. It says on the screen what it is doing, step by step. It is linked high in memory, at `0x81100000` and not at the usual `0x81000000`: built with libogc 3, a program linked there stops on a console before it has drawn anything (`forwarder/Makefile` says why). `forwarder/channel/` packs it into the two channel WADs (Wii and Wii U) from a template channel, with the pack's own pictures in the banner; its README says how, what was tested, why the first channels stayed black on a console, and why the banner is not packed by the usual tool. In the Wii's channel it is the first content itself, with no loader in front of it (that README says why).
- The launcher installs its own channel (0.13.0): a pack that sets `RRC_PACK_CHANNEL` in `packs/<pack>.h` (its title and the folder and names of its two WADs, the ones `forwarder/channel/` makes) gets an entry in the menu, **Wii Menu channel**, that installs the WAD for the console it runs on (the Wii U one on a Wii U) through the system software's own calls, as WAD managers do (`source/pack_channel.c`, `source/wadfile.c`). Only a WAD of the pack's own title is installed. The WADs are signed the homebrew way: the system software takes them once two of its checks are switched off in its memory, which needs the hardware access the Homebrew Channel gives a program whose meta.xml asks for it (`<ahb_access/>`). The launcher keeps that access over its own IOS reload (`rrc_channel_keep_ahb`, before it), switches the checks off for the install only, and reads the installed title back afterwards. The byte patterns are the long-known ones (libruntimeiospatch and the tools before it); the code is new. Started otherwise (from the channel itself), the entry only says whether the channel is installed. In Dolphin, whose system software takes no homebrew signature, it says how Dolphin installs a WAD itself; `EXTRA_CFLAGS=-DRRC_TEST_CHANNEL=1` lets a test build try anyway.
- The launcher starts with its menu (0.14.0, pack mode): Start, the save folder, the Wii Menu channel, Exit. It stays until something is chosen, and the game never starts by itself. Before, it started after five seconds as Retro Rewind's launcher does, with B in that time for the menu; on a console the Wii Remote is often not connected yet by then. Only a restart that the game itself asked for (`restart`) goes past the menu. Every connected Wii Remote and GameCube controller works the menus, not just the first (`source/pad.c`). A freshly installed beta that has not shown yet that it starts is no longer counted as tried while the menu waits (`rrc_pack_install_menu`): leaving the menu three times must not bring the old beta back.
- runtime-ext's table of SD card functions has a 13th entry, `unlink` (all builds; Retro Rewind's code uses the first twelve), and in pack mode a 14th, the card's free space in KB (`RRC_PACK_FEATURE_FREE`).
- **NTSC-K** (all builds): `runtime-ext/linker-K.ld` and the Korean disc's addresses in `source/loader/loader_addrs.h`.
- **Newer devkitPro** (all builds; found with devkitPPC r48 / libogc 3.2.1):
  - `source/time.h` takes `gettime` and `diff_msec` from libogc's header: they are inline functions there since libogc 3.
  - `source/loader/loader.c` has its own position-independent cache routines for the copied start code. libogc 3's `DCFlushRange` calls another function, so the copy of it crashed.
  - `source/gui.c`: libogc 3's `CON_Init` takes the console's right and bottom edge where libogc 2 took its width and height.
  - The Retro Rewind build itself does not link against libogc 3 yet (its network libraries were made for libogc 2).
- Pack mode only: when `IOS_ReloadIOS(37)` fails (an emulator without system software installed), IOS 36 is tried and then the launcher goes on with the IOS it has.
- `runtime-ext/Makefile`: the objects depend on the shared headers (a changed `version.h` left an old runtime-ext behind, which the launcher then refused).
- `build.sh` builds on Windows from Git Bash with devkitPro's packages unpacked in `C:\devkitPro` (no installer, no msys2).

### Building for a pack

```
make PACK=luminous pack-release
```

gives `build-luminous/release`: `apps/LuminousLauncher` (for the Homebrew Channel) and `LuminousLauncher` (the runtime-ext files), both for the SD card's root, next to the pack. `PACK=classic` gives `build-classic/release` with `apps/CTGPClassicLauncher` and `CTGPClassicLauncher`. Only `wii-dev` and `ppc-mxml` are needed.

The packs' builds share `runtime-ext/build` and the files in the root folder, which don't notice another `PACK`: run `make PACK=<pack> clean` in between.

Test builds: `EXTRA_CFLAGS=-DRRC_STDIO_REPORT=1` sends what the launcher prints to the debug log (Dolphin shows it when the `.elf` is started with its debugger on); `EXTRA_CFLAGS=-DRRC_TEST_MENU=1` changes a pixel of the text console's menu all the time, for a picture of it from an emulator (which only keeps frames that differ); `EXTRA_CFLAGS=-DRRC_TEST_INSTALL=1` prints each step of an install to the debug port (`rrc_test_print`: Dolphin's log has it however the program was started), asks nothing, and ends the launcher where the card's `<launcher's folder>/.teststop` says (`source/pack_install.c`), as if it had been cut off there.

### Motivation

This channel is set to replace the existing Riivolution-based launcher. It solves a number of issues with that launcher:

- It is very overengineered and contains many unused features,
- It takes a long time to initially load,
- It is difficult and time consuming to maintain,
- It has a tendency to randomly hardlock and/or crash,
- It doesn't work with Dolphin.

In addition, a new channel would allow us to add novel features such as a quick launch to skip menus and get right into playing.

### Technical Details

This channel is intended to be a drop-in replacement launcher for the exiting Riivolution-based channel (as well as Riivolution itself). This is achieved by providing custom DVD patches (as well as code patches) which are sourced with the provided XML patch document which ships with the distribution itself. When launching, the DVD routines are patched to redirect some file reads from the DVD to the SD card. This allows custom content to be loaded (and for simple extensibility, merely by adding to the XML document).

The channel is designed to be simple, but its code does contain some novel features designed to improve stability, reliability, and to make it easier to maintain and extend. A lot of the code is commented, especially subsystems; see `source/result.c` as an example.

### Building

In order to build this project, you need:

- [DevkitPro](https://devkitpro.org/wiki/Getting_Started), specifically all packages in the `wii-dev`, `ppc-dev` and `ppc-mxml` groups.
- Additional libraries: libcurl (the `install-libs.sh` script can install them for you)

This project uses a `Makefile` for building the project: running `make` in the root directory will build the project and produce a `RR-Launcher.dol` file (the main DOL that starts the channel),
as well as `runtime-ext/runtime-ext-*.dol` files, where \* is all supported region codes. This file is loaded before the game and contains patched DVD functions to load RR code from the SD card.

### Contributing

If you would like to see any features added or have any questions or problems, feel free to open an issue on the upstream respository. \
If you would like to contribute, first refer to `Building` above. Once you are able to successfully build and run the channel dol, you can begin contributing. A good place to start is to check out any outstanding issues. All contributions are thoroughly welcome!

Please note that the channel is still largely incomplete and as such is quite fast moving. There may be major changes as the channel matures. Once it is stable, novel contribution will become easier.

### License

This project is licenced via the GPLv3. Use of any material sourced from this project must be licensed similarly or using any later revision of the GPL. Refer to LICENSE, or go to https://www.gnu.org/licenses/, for more information.
