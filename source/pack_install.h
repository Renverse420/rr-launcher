/*
    pack_install.h - installing an update that the pack's game has downloaded (pack mode, see shared/packinstall.h)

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

#ifndef RRC_PACK_INSTALL_H
#define RRC_PACK_INSTALL_H

/* A pack takes part by naming its update folder (packs/<pack>.h) */
#if defined(RRC_PACK_PULSAR) && defined(RRC_PACK_UPDATE_DIR)
#define RRC_PACK_INSTALLS 1

#include <gctypes.h>

/*
    To be called before anything of the pack is read (its version, its XML, its files).

    If the game has left an install list, the update is checked and put into the pack's folder; an install that was cut
    short is finished; an installed beta that has started is made final (its backups go); one that has not started in
    several tries is undone. Tells the player on the screen what it does, and asks for nothing unless something went wrong.

    Returns true if the pack's files were changed by this call.
*/
bool rrc_pack_install_pending(void *xfb);

#endif

#endif
