/*
    sha256.h - SHA-256, for checking the files of an update before they are installed (pack_install.c)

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

#ifndef RRC_SHA256_H
#define RRC_SHA256_H

#include <gctypes.h>

#define RRC_SHA256_SIZE 32

struct rrc_sha256
{
    u32 state[8];
    u64 length; /* in bytes, of everything given so far */
    u8 block[64];
    u32 filled; /* bytes of `block' in use */
};

void rrc_sha256_init(struct rrc_sha256 *sha);
void rrc_sha256_update(struct rrc_sha256 *sha, const void *data, u32 size);
void rrc_sha256_final(struct rrc_sha256 *sha, u8 digest[RRC_SHA256_SIZE]);

#endif
