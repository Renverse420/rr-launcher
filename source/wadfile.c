/*
    wadfile.c - where the parts of a channel's WAD file are (pack mode: the launcher installs its own channel, pack_channel.c)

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

#if defined(RRC_PACK_CHANNEL) || defined(RRC_WADFILE_TEST)

#include "wadfile.h"
#include <string.h>

#define SIGNATURE_RSA2048 0x00010001 /* what a ticket's and a TMD's signature is: its type, then 0x100 bytes, then 0x3C of padding */
#define TYPE_INSTALLABLE 0x4973      /* "Is": a WAD with a title to install (and not "ib", a boot2) */

static uint16_t be16(const uint8_t *p)
{
    return (uint16_t)(p[0] << 8 | p[1]);
}

static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static uint64_t be64(const uint8_t *p)
{
    return (uint64_t)be32(p) << 32 | be32(p + 4);
}

static uint32_t up(uint32_t n, uint32_t to)
{
    return (n + to - 1) & ~(to - 1);
}

/* Whether `size' bytes from `offset' are within a file of `file_size' bytes (without overflow) */
static bool fits(uint64_t offset, uint64_t size, uint32_t file_size)
{
    return offset <= file_size && size <= file_size - offset;
}

bool rrc_wad_read_header(const uint8_t *header, uint32_t file_size, struct rrc_wad *wad)
{
    memset(wad, 0, sizeof(*wad));
    if (file_size < RRC_WAD_HEADER_SIZE || be32(header) != RRC_WAD_HEADER_SIZE || be16(header + 4) != TYPE_INSTALLABLE)
        return false;
    uint32_t cert_size = be32(header + 0x08), crl_size = be32(header + 0x0C), ticket_size = be32(header + 0x10);
    uint32_t tmd_size = be32(header + 0x14), data_size = be32(header + 0x18);
    /* sizes no channel comes near: a ticket is 0x2A4 bytes, a TMD 0x1E4 + 36 per content, the certificates about 0xA00 */
    if (cert_size == 0 || cert_size > 0x10000 || crl_size > 0x10000 || ticket_size < 0x2A4 || ticket_size > 0x1000 ||
        tmd_size < RRC_WAD_TMD_CONTENTS + RRC_WAD_CONTENT_RECORD || tmd_size > RRC_WAD_TMD_CONTENTS + RRC_WAD_MAX_CONTENTS * RRC_WAD_CONTENT_RECORD ||
        data_size == 0 || data_size > file_size)
        return false;
    wad->file_size = file_size;
    wad->cert_offset = up(RRC_WAD_HEADER_SIZE, 0x40);
    wad->cert_size = cert_size;
    uint32_t crl_offset = up(wad->cert_offset + cert_size, 0x40);
    wad->ticket_offset = up(crl_offset + crl_size, 0x40);
    wad->ticket_size = ticket_size;
    wad->tmd_offset = up(wad->ticket_offset + ticket_size, 0x40);
    wad->tmd_size = tmd_size;
    wad->data_offset = up(wad->tmd_offset + tmd_size, 0x40);
    wad->data_size = data_size;
    return fits(wad->cert_offset, cert_size, file_size) && fits(wad->ticket_offset, ticket_size, file_size) &&
           fits(wad->tmd_offset, tmd_size, file_size) && fits(wad->data_offset, data_size, file_size);
}

bool rrc_wad_read_tmd(const uint8_t *tmd, struct rrc_wad *wad)
{
    if (be32(tmd) != SIGNATURE_RSA2048)
        return false;
    uint16_t count = be16(tmd + 0x1DE);
    if (count == 0 || count > RRC_WAD_MAX_CONTENTS || wad->tmd_size != RRC_WAD_TMD_CONTENTS + count * RRC_WAD_CONTENT_RECORD)
        return false;
    wad->title_id = be64(tmd + 0x18C);
    wad->title_version = be16(tmd + 0x1DC);
    wad->content_count = count;
    uint32_t at = wad->data_offset;
    for (uint16_t i = 0; i < count; i++)
    {
        const uint8_t *record = tmd + RRC_WAD_TMD_CONTENTS + i * RRC_WAD_CONTENT_RECORD;
        struct rrc_wad_content *content = &wad->contents[i];
        content->id = be32(record);
        content->index = be16(record + 4);
        content->type = be16(record + 6);
        content->size = be64(record + 8);
        if (content->size == 0 || content->size > wad->data_size)
            return false;
        content->offset = at;
        /* the content as stored (encrypted, so a multiple of 16) has to be within the data part. An install hands it over with its
           padding to 0x40, as WAD managers always have, unless the file ends before that (a last content without padding) */
        if (!fits(at, up((uint32_t)content->size, 16), wad->data_offset + wad->data_size))
            return false;
        content->stored = fits(at, up((uint32_t)content->size, 0x40), wad->file_size) ? up((uint32_t)content->size, 0x40) : up((uint32_t)content->size, 16);
        at += up((uint32_t)content->size, 0x40);
    }
    return true;
}

uint64_t rrc_wad_ticket_title(const uint8_t *ticket)
{
    return be32(ticket) == SIGNATURE_RSA2048 ? be64(ticket + 0x1DC) : 0;
}

int rrc_find_places(const uint8_t *from, const uint8_t *to, const uint8_t *find, uint32_t size, uint32_t at, const uint8_t **places, int max)
{
    int count = 0;
    uint32_t span = size > at + 1 ? size : at + 1; /* what has to be before `to' */
    for (const uint8_t *p = from; to - p >= (long)span; p++)
    {
        if (p[0] != find[0] || memcmp(p, find, size) != 0)
            continue;
        if (count == max)
            return max + 1;
        places[count++] = p;
    }
    return count;
}

bool rrc_wad_same_contents(const uint8_t *tmd_a, uint32_t size_a, const uint8_t *tmd_b, uint32_t size_b)
{
    /* everything but the signature: the issuer, the title and its type, the access rights, the version, the boot content, the contents
       with their SHA-1s. (A WAD signed again, the same otherwise, counts as another one: installing it again does no harm.) */
    const uint32_t from = 0x140;
    return size_a == size_b && size_a > from && memcmp(tmd_a + from, tmd_b + from, size_a - from) == 0;
}

#endif
