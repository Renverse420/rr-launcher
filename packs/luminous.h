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

/* The drawn screen (source/ui.c) in place of the text console, in the look of the pack's own menus and windows (RRC_UI_LINES):
   black boxes with thin light lines, a window as a dark frame around a chequered inside with its buttons under it, what is
   chosen lit and in the cream of the game's own buttons. The bar goes around the colour wheel as the one in the game's
   download window does. */
#define RRC_PACK_UI 1
#define RRC_UI_LINES 1
#define RRC_UI_CHOSEN_TOP 30, 30, 36
#define RRC_UI_CHOSEN_BOTTOM 8, 8, 11
#define RRC_UI_CHOSEN_RIM 255, 255, 255
#define RRC_UI_CHOSEN_SHADE 0, 0, 0
#define RRC_UI_CHOSEN_TEXT 255, 246, 200
#define RRC_UI_TITLE 255, 240, 176
#define RRC_UI_BAR_HUES 310.0f, 135.0f

/* The picture behind it (640 x 480; packs/luminous/make_banner.py makes both from the pack's own menu textures): for a
   4:3 screen, and drawn wider and squeezed for a console set to 16:9. The same two files in the pack's folder on the card
   are used in their place: the look can then change with a beta. (That folder's banner4_3.png and banner16_9.png are
   launcher 0.11.0's, which wrote into a frame for its text console in the middle of them: they stay for a card that still
   has that launcher.) */
#define RRC_PACK_BANNER "../packs/luminous/screen4_3.png"
#define RRC_PACK_BANNER_WIDE "../packs/luminous/screen16_9.png"
#define RRC_PACK_LOOK_DIR "/" RRC_RETRO_REWIND_BASE_DIR "/Launcher"
#define RRC_PACK_LOOK_NARROW "screen4_3.png"
#define RRC_PACK_LOOK_WIDE "screen16_9.png"

/* The launcher's own channel for the Wii Menu (forwarder/, source/pack_channel.c): the settings menu's entry installs it, from the
   WADs the pack's zip has in its wad folder, the one for a Wii U on a Wii U. Only from the Homebrew Channel (meta.xml's ahb_access).
   Its title is 00010001 and the four letters the WADs are packed with (forwarder/channel/pack_channel.ps1 -Id ULUM). */
#define RRC_PACK_CHANNEL 1
#define RRC_PACK_CHANNEL_TITLE 0x00010001554C554DULL
#define RRC_PACK_CHANNEL_FOLDER "wad/LuminousLauncher"
#define RRC_PACK_CHANNEL_DIR "/" RRC_PACK_CHANNEL_FOLDER
#define RRC_PACK_CHANNEL_WAD_WII "Luminous Launcher Channel (Wii).wad"
#define RRC_PACK_CHANNEL_WAD_WIIU "Luminous Launcher Channel (Wii U).wad"

#endif
