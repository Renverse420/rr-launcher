/*
    wadfile.h - where the parts of a channel's WAD file are (pack mode: the launcher installs its own channel, pack_channel.c)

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

#ifndef RRC_WADFILE_H
#define RRC_WADFILE_H

/*
    Only reads numbers out of bytes (big-endian, whatever the machine): no console call, so that it also builds on a PC for a test.
    A WAD: a 0x20-byte header, then the certificates, the revocation list, the ticket, the TMD and the contents, each part starting
    on a multiple of 0x40, the contents in the TMD's order, each one as stored (encrypted), padded to 0x40.
*/
#if defined(RRC_PACK_CHANNEL) || defined(RRC_WADFILE_TEST)

#include <stdint.h>
#include <stdbool.h>

#define RRC_WAD_HEADER_SIZE 0x20
#define RRC_WAD_MAX_CONTENTS 16
#define RRC_WAD_TMD_CONTENTS 0x1E4 /* where a TMD's content records begin; 36 bytes each */
#define RRC_WAD_CONTENT_RECORD 36

struct rrc_wad_content
{
    uint32_t id;
    uint16_t index;
    uint16_t type;
    uint64_t size;   /* the content's own size */
    uint32_t offset; /* where it is in the file */
    uint32_t stored; /* how many bytes of the file it takes: its size padded to 0x40 (what an install hands over) */
};

struct rrc_wad
{
    uint32_t file_size;
    uint32_t cert_offset, cert_size;
    uint32_t ticket_offset, ticket_size;
    uint32_t tmd_offset, tmd_size;
    uint32_t data_offset, data_size;
    uint64_t title_id; /* the TMD's */
    uint16_t title_version;
    uint16_t content_count;
    struct rrc_wad_content contents[RRC_WAD_MAX_CONTENTS];
};

/* The header's numbers: where each part is. False: not a WAD this launcher installs (an installable one, "Is"), or the parts don't fit in the file */
bool rrc_wad_read_header(const uint8_t *header, uint32_t file_size, struct rrc_wad *wad);

/* The TMD (wad->tmd_size bytes): title, version, contents, and where each content is. False: a TMD that doesn't fit its own numbers */
bool rrc_wad_read_tmd(const uint8_t *tmd, struct rrc_wad *wad);

/* A ticket's title (it has to be the TMD's) */
uint64_t rrc_wad_ticket_title(const uint8_t *ticket);

/* Whether a TMD (an installed one, from the console) has the same version and contents (ids, indexes, types, sizes and SHA-1s) as the WAD's */
bool rrc_wad_same_contents(const uint8_t *tmd_a, uint32_t size_a, const uint8_t *tmd_b, uint32_t size_b);

/* (For pack_channel.c's look through IOS's memory, here to be tested on a PC too.) The places of `find' (`size' bytes) from `from' on,
   with the byte `at' from each still before `to': at most `max' of them go to `places'. How many there are; `max' + 1 if more. */
int rrc_find_places(const uint8_t *from, const uint8_t *to, const uint8_t *find, uint32_t size, uint32_t at, const uint8_t **places, int max);

#endif

#endif
