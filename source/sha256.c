/*
    sha256.c - SHA-256 (FIPS 180-4), written for this launcher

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

#include <string.h>

#include "sha256.h"

static const u32 round_constants[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

#define ROTR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

static void transform(struct rrc_sha256 *sha, const u8 *block)
{
    u32 w[64];
    for (int i = 0; i < 16; i++)
        w[i] = ((u32)block[i * 4] << 24) | ((u32)block[i * 4 + 1] << 16) | ((u32)block[i * 4 + 2] << 8) | (u32)block[i * 4 + 3];
    for (int i = 16; i < 64; i++)
    {
        u32 s0 = ROTR(w[i - 15], 7) ^ ROTR(w[i - 15], 18) ^ (w[i - 15] >> 3);
        u32 s1 = ROTR(w[i - 2], 17) ^ ROTR(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }

    u32 a = sha->state[0], b = sha->state[1], c = sha->state[2], d = sha->state[3];
    u32 e = sha->state[4], f = sha->state[5], g = sha->state[6], h = sha->state[7];
    for (int i = 0; i < 64; i++)
    {
        u32 s1 = ROTR(e, 6) ^ ROTR(e, 11) ^ ROTR(e, 25);
        u32 ch = (e & f) ^ (~e & g);
        u32 t1 = h + s1 + ch + round_constants[i] + w[i];
        u32 s0 = ROTR(a, 2) ^ ROTR(a, 13) ^ ROTR(a, 22);
        u32 maj = (a & b) ^ (a & c) ^ (b & c);
        u32 t2 = s0 + maj;
        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }
    sha->state[0] += a;
    sha->state[1] += b;
    sha->state[2] += c;
    sha->state[3] += d;
    sha->state[4] += e;
    sha->state[5] += f;
    sha->state[6] += g;
    sha->state[7] += h;
}

void rrc_sha256_init(struct rrc_sha256 *sha)
{
    static const u32 start[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    memcpy(sha->state, start, sizeof(start));
    sha->length = 0;
    sha->filled = 0;
}

void rrc_sha256_update(struct rrc_sha256 *sha, const void *data, u32 size)
{
    const u8 *bytes = (const u8 *)data;
    sha->length += size;

    if (sha->filled != 0)
    {
        u32 take = 64 - sha->filled;
        if (take > size)
            take = size;
        memcpy(sha->block + sha->filled, bytes, take);
        sha->filled += take;
        bytes += take;
        size -= take;
        if (sha->filled < 64)
            return;
        transform(sha, sha->block);
        sha->filled = 0;
    }

    while (size >= 64)
    {
        transform(sha, bytes);
        bytes += 64;
        size -= 64;
    }

    if (size != 0)
    {
        memcpy(sha->block, bytes, size);
        sha->filled = size;
    }
}

void rrc_sha256_final(struct rrc_sha256 *sha, u8 digest[RRC_SHA256_SIZE])
{
    u64 bits = sha->length * 8;
    u8 end[72];
    u32 pad = sha->filled < 56 ? 56 - sha->filled : 120 - sha->filled;
    memset(end, 0, sizeof(end));
    end[0] = 0x80;
    for (int i = 0; i < 8; i++)
        end[pad + i] = (u8)(bits >> (56 - i * 8));
    rrc_sha256_update(sha, end, pad + 8);

    for (int i = 0; i < 8; i++)
    {
        digest[i * 4] = (u8)(sha->state[i] >> 24);
        digest[i * 4 + 1] = (u8)(sha->state[i] >> 16);
        digest[i * 4 + 2] = (u8)(sha->state[i] >> 8);
        digest[i * 4 + 3] = (u8)sha->state[i];
    }
}
