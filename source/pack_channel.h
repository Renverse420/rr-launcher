/*
    pack_channel.h - the launcher installs its own channel on the Wii Menu (pack mode, RRC_PACK_CHANNEL in packs/<pack>.h)

    Copyright (C) 2026  contributors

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

#ifndef RRC_PACK_CHANNEL_H
#define RRC_PACK_CHANNEL_H

#ifdef RRC_PACK_CHANNEL

#include <stdbool.h>

/* main.c, right before the launcher's IOS reload: started from the Homebrew Channel with its hardware access (meta.xml's ahb_access),
   the running IOS is told to keep that access for the IOS that comes next. Without it nothing can install the channel. */
void rrc_channel_keep_ahb(void);

/* What the settings menu's entry shows */
struct rrc_channel_entry
{
    const char *value; /* Install, Update, Installed... */
    const char *below; /* a short line about it */
};

/* Looks at the card and at the console (once, and again after an install): what the entry is to show */
void rrc_channel_check(struct rrc_channel_entry *entry);

/* A on the entry: asks, installs (or says why it can't), and says how it went */
void rrc_channel_on_press(void *xfb);

#endif

#endif
