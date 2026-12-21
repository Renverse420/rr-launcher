/*
    packs/classic.h - CTGP Classic (make PACK=classic)

    A Pulsar pack made from the same code as Luminous Redux: packs/luminous.h says what RRC_PACK_PULSAR turns on.
*/
#ifndef RRC_PACK_H
#define RRC_PACK_H

#define RRC_PACK_PULSAR 1

/* shown on screen */
#define RRC_PACK_NAME "CTGP Classic"
#define RRC_PACK_LAUNCHER_NAME "CTGP Classic Launcher"

/* the pack's folder on the SD card, and the launcher's own (runtime-ext-*.dol, Loader.pul, its settings) */
#define RRC_RETRO_REWIND_BASE_DIR "ctgpclassicB"
#define RRC_RETRO_REWIND_CHANNEL_DIR "CTGPClassicLauncher"

#define RRC_RIIVO_XML_PATH "/riivolution/ctgpclassic.xml"
/* the <option> whose choices start the pack */
#define RRC_PACK_OPTION "CTGP Classic + Save To SD Options"

/* Binaries/Version.txt: the beta's number on its first line, its name ("v5 Beta 29") on the second.
   Older betas' code doesn't know the launcher and crashes at its first file lookup. */
#define RRC_PACK_VERSION_FILE "/" RRC_RETRO_REWIND_BASE_DIR "/Binaries/Version.txt"
#define RRC_PACK_MIN_VERSION 29
#define RRC_PACK_BETA_NAME "v5 Beta"

/* Loader.pul is written to 0x80004000, where there is room up to the game's first function */
#define RRC_PACK_LOADER_MAX 0x1F34

/* For the game's own restart (shared/packblock.h): where the release puts this program (packs/classic.mk's PACK_APP_DIR),
   and the note the game leaves for it */
#define RRC_PACK_APP_DOL "/apps/CTGPClassicLauncher/boot.dol"
#define RRC_PACK_RESTART_NOTE "/" RRC_RETRO_REWIND_CHANNEL_DIR "/.restart"

/* Updates the game has downloaded are installed by the launcher (shared/packinstall.h, source/pack_install.c): the folder
   the game keeps them in, and the folder inside the pack's that is the player's own and is never written to */
#define RRC_PACK_UPDATE_DIR "/ctgpclassic/Update"
#define RRC_PACK_INSTALL_KEEP "My Stuff"

/* The game's own note that it has tried to restart itself (packs/luminous.h has more on it) */
#define RRC_PACK_RESTART_ATTEMPT RRC_PACK_UPDATE_DIR "/Restart.pul"

/* The drawn screen (source/ui.c) in place of the text console. Its colours are Classic's already: the orange of its menus */
#define RRC_PACK_UI 1

/* The picture behind it (640 x 480; packs/classic/make_screen.py makes both from the pack's own menu textures): for a 4:3 screen, and
   drawn wider and squeezed for a console set to 16:9. The same two files in the pack's folder on the card are used in their
   place: the look can then change with a beta. */
#define RRC_PACK_BANNER "../packs/classic/banner4_3.png"
#define RRC_PACK_BANNER_WIDE "../packs/classic/banner16_9.png"
#define RRC_PACK_LOOK_DIR "/" RRC_RETRO_REWIND_BASE_DIR "/Launcher"

/* The launcher's own channel for the Wii Menu (forwarder/, source/pack_channel.c): the settings menu's entry installs it, from the
   WADs the pack's zip has in its wad folder, the one for a Wii U on a Wii U. Only from the Homebrew Channel (meta.xml's ahb_access).
   Its title is 00010001 and the four letters the WADs are packed with (forwarder/channel/pack_channel.ps1 -Id UCTC). */
#define RRC_PACK_CHANNEL 1
#define RRC_PACK_CHANNEL_TITLE 0x0001000155435443ULL
#define RRC_PACK_CHANNEL_FOLDER "wad/CTGPClassicLauncher"
#define RRC_PACK_CHANNEL_DIR "/" RRC_PACK_CHANNEL_FOLDER
#define RRC_PACK_CHANNEL_WAD_WII "CTGP Classic Launcher Channel (Wii).wad"
#define RRC_PACK_CHANNEL_WAD_WIIU "CTGP Classic Launcher Channel (Wii U).wad"

#endif
