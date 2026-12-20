/*
    packinstall.h - an update that a pack's game has downloaded, for the launcher to install (pack mode, see packs/)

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

#ifndef RRC_PACKINSTALL_H
#define RRC_PACKINSTALL_H

#include "types.h"

/*
    A pack's game downloads a newer beta of the pack by itself. Started by Riivolution it can only keep those files next
    to its saves and use them on top of the pack. Started by this launcher (which says so in its block, RRC_PACK_FEATURE_INSTALL)
    it writes this list next to the downloaded files instead, restarts into the launcher, and the launcher puts the files
    where they belong before it looks at the pack: the card then holds the new beta itself.

    All of it is in the pack's update folder (RRC_PACK_UPDATE_DIR, "/LumRedux/Update"):
        Install.pul   the list: a header, the stored files it needs (sources) and what to do with them (ops).
                      Written by the game, never changed by the launcher, deleted when the install is over either way.
        <12 hex>      a stored file, named after the start of its SHA-256
        New/<4 hex>   an op's file, taken out of a stored one (a bundle's member), complete before anything is replaced
        Old/<4 hex>   what an op replaced or removed, until the new beta has shown that it starts;
        Old/<4 hex>.new  (empty) the op's target was not there before
        Old/<4 hex>.fs, .fo, .del  only after a move that was cut in the middle (pack_install.c, "two names, one file")
        Good.pul      the game's note that the installed beta reached the title screen (level 1) or the main menu (level 2)
        Result.pul    the launcher's note for the game when an install did not happen or was undone
    How far the launcher has got is told by empty files, so that a cut can never leave a half-written state:
        Commit.pul    everything was checked and is complete: the files are being moved into place (can be done again)
        Trial.pul     they are in place; Start1.pul, Start2.pul... count the launcher's starts since, until Good.pul is there
        Undo.pul      the old files are being put back (can be done again)

    The pack's code has a copy of these declarations (PulsarEngine/Update/UpdateInstall.hpp). Everything is big-endian.
*/

#define RRC_INSTALL_FILE "Install.pul"
#define RRC_INSTALL_GOOD_FILE "Good.pul"
#define RRC_INSTALL_RESULT_FILE "Result.pul"
#define RRC_INSTALL_NEW_DIR "New"
#define RRC_INSTALL_OLD_DIR "Old"
#define RRC_INSTALL_COMMIT_FILE "Commit.pul"
#define RRC_INSTALL_TRIAL_FILE "Trial.pul"
#define RRC_INSTALL_UNDO_FILE "Undo.pul"
#define RRC_INSTALL_START_FILE "Start%d.pul"

#define RRC_INSTALL_MAGIC 0x4C555049 /* 'LUPI' */
#define RRC_INSTALL_VERSION 1

#define RRC_INSTALL_MAX_SOURCES 256
#define RRC_INSTALL_MAX_OPS 1024

struct rrc_install_header
{
    u32 magic;
    u16 version;
    u16 zero0;
    u32 zero1[2];
    u8 hash[32];  /* 0x10 SHA-256 of everything from `number' (0x30) to the end of the file */
    u32 number;   /* 0x30 the beta these files make of the pack */
    u32 base;     /* 0x34 the beta the pack has to be for them (the number in its Version.txt) */
    char name[24]; /* 0x38 "Beta 129" */
    u16 source_count; /* 0x50 */
    u16 op_count;
    u32 total_size; /* 0x54 of this file: header, sources, ops */
    u32 zero2[2];
}; /* 0x60 */

/* A stored file: its name is the first 12 hex digits of its SHA-256, which is how the launcher checks it */
struct rrc_install_source
{
    char name[16];
    u32 size;
    u32 zero[3];
}; /* 0x20 */

#define RRC_INSTALL_OP_DELETE 1   /* the target goes (no source) */
#define RRC_INSTALL_OP_WHOLE 2    /* the source is this one file and no other op uses it: it is moved, not copied */
#define RRC_INSTALL_OP_LAUNCHER 4 /* one of the launcher's own files (its program, runtime-ext, Loader.pul): placed last, all or none */
#define RRC_INSTALL_NO_SOURCE 0xFFFF

struct rrc_install_op
{
    char target[112]; /* path on the card, "/LumReduxBETA/Tracks/282.szs" */
    u16 source;       /* index into the sources; RRC_INSTALL_NO_SOURCE for a delete */
    u16 flags;        /* RRC_INSTALL_OP_... */
    u32 offset;       /* the part of the source that is the file */
    u32 size;
    u32 zero;
}; /* 0x80 */

/* The game's note: the installed beta has started */
#define RRC_INSTALL_GOOD_MAGIC 0x4C555047 /* 'LUPG' */
#define RRC_INSTALL_GOOD_TITLE 1          /* the title screen came up: more starts are allowed before the old pack comes back */
#define RRC_INSTALL_GOOD_MENU 2           /* the main menu (or the online menu): it stays */
struct rrc_install_good
{
    u32 magic;
    u32 number;
    u32 level;
    u32 zero;
}; /* 0x10 */

/* The launcher's note for the game, which shows it once and deletes it */
#define RRC_INSTALL_RESULT_MAGIC 0x4C555046 /* 'LUPF' */
enum rrc_install_result
{
    RRC_INSTALL_RESULT_DAMAGED = 1, /* a stored file was missing or wrong: nothing was touched, the download has to be done again */
    RRC_INSTALL_RESULT_CARD = 2,    /* the card could not be written (full, protected, an error): the pack is as it was */
    RRC_INSTALL_RESULT_NOSTART = 3  /* the new beta did not start in three tries: the old pack is back */
};
struct rrc_install_result_note
{
    u32 magic;
    u32 result;
    u32 number; /* the beta that was to be installed */
    u32 base;   /* the beta the pack is */
    char name[24];
    u32 zero[6];
}; /* 0x40 */

/* Starts of an installed beta without its Good.pul before the old pack comes back: without any note, and with the title's */
#define RRC_INSTALL_MAX_STARTS 3
#define RRC_INSTALL_MAX_STARTS_TITLE 6

#endif
