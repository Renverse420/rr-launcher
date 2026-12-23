/*
    pack.h - helpers of the pack mode (a Pulsar pack other than Retro Rewind, see packs/)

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

#ifndef RRC_PACK_HELPERS_H
#define RRC_PACK_HELPERS_H

#ifdef RRC_PACK_PULSAR

#include <gctypes.h>
#include <mxml.h>

/* What stands in front of a beta's number in this pack's names ("Beta 127"; a pack's own header can say "v5 Beta") */
#ifndef RRC_PACK_BETA_NAME
#define RRC_PACK_BETA_NAME "Beta"
#endif

/*
    The pack's version (RRC_PACK_VERSION_FILE): returns the number on its first line, 0 if there is no such file,
    and copies its name (the second line, "Beta 124") to `name'.
*/
int rrc_pack_read_version(char *name, int name_size);

/*
    Whether the game restarted itself into the launcher (it leaves RRC_PACK_RESTART_NOTE first, and from the betas that can,
    passes RRC_PACK_RESTART_ARGUMENT: shared/packblock.h): true once, the note is deleted. `argc' and `argv' are main's.
    The launcher then starts the game again at once, without its menu.
*/
bool rrc_pack_restart_requested(int argc, char **argv);
/* What it answered, for the block that the game is given (loader.c) */
extern bool rrc_pack_is_restart;

/* Fills in Riivolution's variables of an external path: {$__gameid} (RMC), {$__region} (P), {$__maker} (01). */
void rrc_pack_resolve_path(const char *in, char *out, int out_size);

/* The <wiidisc> element of a loaded XML: the top node itself, or below an <?xml ?> declaration. */
mxml_node_t *rrc_pack_wiidisc(mxml_node_t *top);

/* The choices of the pack's option (RRC_PACK_OPTION), in the XML's order. */
int rrc_pack_choice_count(mxml_node_t *top);
mxml_node_t *rrc_pack_choice(mxml_node_t *top, int index);

/*
    The save folder a choice gives: the <savegame external> of one of its patches, variables filled in.
    Returns false if the choice has none (the console's own save is used then).
*/
bool rrc_pack_choice_save_folder(mxml_node_t *top, mxml_node_t *choice, char *out, int out_size);

#endif

#endif
