/*
    packs/luminous.h - Luminous Redux (make PACK=luminous)

    A Pulsar pack other than Retro Rewind. RRC_PACK_PULSAR turns on the pack mode:
    - the pack's folder and XML are the ones Riivolution uses, so one SD card works with both;
    - the XML has one option whose choices each start the pack with another save folder (<savegame external=...>);
      the launcher's menu offers them and tells the game the folder (shared/packblock.h);
    - My Stuff is a setting in the game, and updates are downloaded by the game: neither is in the launcher's menu.
*/
#ifndef RRC_PACK_H
#define RRC_PACK_H

#define RRC_PACK_PULSAR 1

/* shown on screen */
#define RRC_PACK_NAME "Luminous Redux"
#define RRC_PACK_LAUNCHER_NAME "Luminous Launcher"

/* the pack's folder on the SD card, and the launcher's own (runtime-ext-*.dol, Loader.pul, its settings) */
#define RRC_RETRO_REWIND_BASE_DIR "LumReduxBETA"
#define RRC_RETRO_REWIND_CHANNEL_DIR "LuminousLauncher"

#define RRC_RIIVO_XML_PATH "/riivolution/LuminousReduxBETA.xml"
/* the <option> whose choices start the pack */
#define RRC_PACK_OPTION "Luminous Redux"

/* Binaries/Version.txt: the beta's number on its first line, its name ("Beta 124") on the second.
   Older betas' code doesn't know the launcher and crashes at its first file lookup. */
#define RRC_PACK_VERSION_FILE "/" RRC_RETRO_REWIND_BASE_DIR "/Binaries/Version.txt"
#define RRC_PACK_MIN_VERSION 126

/* Loader.pul is written to 0x80004000, where there is room up to the game's first function */
#define RRC_PACK_LOADER_MAX 0x1F34

/* For the game's own restart (shared/packblock.h): where the release puts this program (packs/luminous.mk's PACK_APP_DIR),
   and the note the game leaves for it */
#define RRC_PACK_APP_DOL "/apps/LuminousLauncher/boot.dol"
#define RRC_PACK_RESTART_NOTE "/" RRC_RETRO_REWIND_CHANNEL_DIR "/.restart"

/* Updates the game has downloaded are installed by the launcher (shared/packinstall.h, source/pack_install.c): the folder
   the game keeps them in, and the folder inside the pack's that is the player's own and is never written to */
#define RRC_PACK_UPDATE_DIR "/LumRedux/Update"
#define RRC_PACK_INSTALL_KEEP "My Stuff"

/* The game's own note that it has tried to restart itself, which it deletes when it runs again (PulsarEngine/Update/Restart.cpp).
   The launcher deletes it when the game's start argument shows that the restart arrived: if the beta that is then
   installed doesn't start, the old one must not find the note and believe that restarts fail on this console. */
#define RRC_PACK_RESTART_ATTEMPT RRC_PACK_UPDATE_DIR "/Restart.pul"

/* The screen behind the console (640 x 480; packs/luminous/make_banner.py makes both from the pack's own menu textures): for a
   4:3 screen, and drawn wider and squeezed for a console set to 16:9. The same two files in the pack's folder on the card
   are used in their place: the look can then change with a beta. */
#define RRC_PACK_BANNER "../packs/luminous/banner4_3.png"
#define RRC_PACK_BANNER_WIDE "../packs/luminous/banner16_9.png"
#define RRC_PACK_LOOK_DIR "/" RRC_RETRO_REWIND_BASE_DIR "/Launcher"

#endif
