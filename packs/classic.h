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

#define RRC_PACK_BANNER "../packs/classic/banner4_3.png"

#endif
