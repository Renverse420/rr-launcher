/*
    packblock.h - what the launcher tells a Pulsar pack other than Retro Rewind (pack mode, see packs/)

    Copyright (C) 2026  Retro Rewind Team and contributors

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <https://www.gnu.org/licenses/>.
*/

#ifndef RRC_PACKBLOCK_H
#define RRC_PACKBLOCK_H

#include "types.h"

/*
    The block sits in the last 64 bytes of MEM1, which runtime-ext never uses (base.ld), below the signature (0x817ffff8),
    the ABI version (0x817ffffc) and Retro Rewind's bitflags (0x817ffff0). The pack's code checks the signature AND this
    block's magic: only then does it take the launcher's way. Its copy of this struct must match (PulsarEngine/Launcher.hpp).
*/
#define RRC_PACK_BLOCK_ADDRESS 0x817fffc0
#define RRC_PACK_BLOCK_MAGIC 0x504B4C4E /* 'PKLN' */
/* Raised when the block, runtime-ext's addresses or its SD functions change in a way the pack's code has to know. */
#define RRC_PACK_BLOCK_VERSION 1

/* This start of the game was asked for by the game itself (it left the restart note): its restart has worked */
#define RRC_PACK_FLAG_RESTARTED 1

struct rrc_pack_block
{
    u32 magic;
    u32 version;
    /* Folder of the save file (rksys.dat) on the SD card, as the XML's <savegame external> gives it with its
       variables filled in: "/riivolution/save/RetroWFC_NoVR/RMCP". NULL: the console's own save. */
    const char *save_folder;
    u32 flags; /* RRC_PACK_FLAG_... */
    /* For a restart by the game itself (after it has downloaded an update): the launcher's own program on the SD card,
       "/apps/LuminousLauncher/boot.dol", which the game loads and starts in its own place, and the file it leaves first
       so that the launcher starts the game again without waiting. NULL in a launcher from before 0.9.1 (the fields were
       reserved and zero): the game then asks the player to restart by hand. */
    const char *launcher_dol;
    const char *restart_note;
    u32 reserved[2];
};

#endif
