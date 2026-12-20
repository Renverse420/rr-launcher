/*
    loader_addrs.h - DVD patch addresses per region

    Copyright (C) 2025  Retro Rewind Team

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

/*
    These backjmp arrays are created by objdumping C code.

    The offsets are found using versions.txt on the main Pulsar repository.
*/
#ifndef RRC_LOADER_BACKJMP_H
#define RRC_LOADER_BACKJMP_H

#include <gctypes.h>
#include "ppc.h"
#include "../result.h"

enum rrc_dvd_region
{
    // PAL
    RRC_DVD_REGION_P = 0,
    // NTSC America
    RRC_DVD_REGION_E = 1,
    // NTSC Japan
    RRC_DVD_REGION_J = 2,
    // NTSC Korea
    RRC_DVD_REGION_K = 3
};

enum rrc_dvd_function
{
    RRC_DVDF_CONVERT_PATH_TO_ENTRYNUM = 0,
    RRC_DVDF_FAST_OPEN = 1,
    RRC_DVDF_OPEN = 2,
    RRC_DVDF_READ_PRIO = 3,
    RRC_DVDF_CLOSE = 4
};

// This is queried to get the correct DVD function addresses for the region.
const u32 rrc_dvdf_addrs[4][5] =
    {
        // 80000000-*: +0x0
        [RRC_DVD_REGION_P] =
            {
                [RRC_DVDF_CONVERT_PATH_TO_ENTRYNUM] = 0x8015df4c,
                [RRC_DVDF_FAST_OPEN] = 0x8015e254,
                [RRC_DVDF_OPEN] = 0x8015e2bc,
                [RRC_DVDF_READ_PRIO] = 0x8015e834,
                [RRC_DVDF_CLOSE] = 0x8015e568},
        // 8000af24-8000b6b3: -0xa0
        [RRC_DVD_REGION_E] =
            {
                [RRC_DVDF_CONVERT_PATH_TO_ENTRYNUM] = 0x8015deac,
                [RRC_DVDF_FAST_OPEN] = 0x8015e1b4,
                [RRC_DVDF_OPEN] = 0x8015e21c,
                [RRC_DVDF_READ_PRIO] = 0x8015e794,
                [RRC_DVDF_CLOSE] = 0x8015e4c8},
        // 80021bac-80244ddf: -0xe0
        [RRC_DVD_REGION_J] =
            {
                [RRC_DVDF_CONVERT_PATH_TO_ENTRYNUM] = 0x8015de6c,
                [RRC_DVDF_FAST_OPEN] = 0x8015e174,
                [RRC_DVDF_OPEN] = 0x8015e1dc,
                [RRC_DVDF_READ_PRIO] = 0x8015e754,
                [RRC_DVDF_CLOSE] = 0x8015e488},
        // 800ea474-801642f3: +0x78 (found with the versions.txt of a Pulsar source, each compared with PAL's instructions on the disc)
        [RRC_DVD_REGION_K] =
            {
                [RRC_DVDF_CONVERT_PATH_TO_ENTRYNUM] = 0x8015dfc4,
                [RRC_DVDF_FAST_OPEN] = 0x8015e2cc,
                [RRC_DVDF_OPEN] = 0x8015e334,
                [RRC_DVDF_READ_PRIO] = 0x8015e8ac,
                [RRC_DVDF_CLOSE] = 0x8015e5e0}};

// These instructions store the address of the original DVD function in a specific register
// and then jump to it. The only difference in each set is the address being jumped to (i.e., the second instruction)
// We include all 4 for every case for completeness and extensibility, if ever needed.
const u32 rrc_dvdf_backjmp_instrs[4][5][4] = {
    [RRC_DVD_REGION_P] =
        {
            [RRC_DVDF_CONVERT_PATH_TO_ENTRYNUM] = RRC_PPC_BRANCH(0x8015df5c),
            [RRC_DVDF_FAST_OPEN] = RRC_PPC_BRANCH(0x8015e264),
            [RRC_DVDF_OPEN] = RRC_PPC_BRANCH(0x8015e2cc),
            [RRC_DVDF_READ_PRIO] = RRC_PPC_BRANCH(0x8015e844),
            [RRC_DVDF_CLOSE] = RRC_PPC_BRANCH(0x8015e578)},
    [RRC_DVD_REGION_E] =
        {
            [RRC_DVDF_CONVERT_PATH_TO_ENTRYNUM] = RRC_PPC_BRANCH(0x8015debc),
            [RRC_DVDF_FAST_OPEN] = RRC_PPC_BRANCH(0x8015e1c4),
            [RRC_DVDF_OPEN] = RRC_PPC_BRANCH(0x8015e22c),
            [RRC_DVDF_READ_PRIO] = RRC_PPC_BRANCH(0x8015e7a4),
            [RRC_DVDF_CLOSE] = RRC_PPC_BRANCH(0x8015e4d8)},
    [RRC_DVD_REGION_J] =
        {
            [RRC_DVDF_CONVERT_PATH_TO_ENTRYNUM] = RRC_PPC_BRANCH(0x8015de7c),
            [RRC_DVDF_FAST_OPEN] = RRC_PPC_BRANCH(0x8015e184),
            [RRC_DVDF_OPEN] = RRC_PPC_BRANCH(0x8015e1ec),
            [RRC_DVDF_READ_PRIO] = RRC_PPC_BRANCH(0x8015e764),
            [RRC_DVDF_CLOSE] = RRC_PPC_BRANCH(0x8015e498)},
    [RRC_DVD_REGION_K] =
        {
            [RRC_DVDF_CONVERT_PATH_TO_ENTRYNUM] = RRC_PPC_BRANCH(0x8015dfd4),
            [RRC_DVDF_FAST_OPEN] = RRC_PPC_BRANCH(0x8015e2dc),
            [RRC_DVDF_OPEN] = RRC_PPC_BRANCH(0x8015e344),
            [RRC_DVDF_READ_PRIO] = RRC_PPC_BRANCH(0x8015e8bc),
            [RRC_DVDF_CLOSE] = RRC_PPC_BRANCH(0x8015e5f0)}};

// We need to be able to jump to the custom functions.
// These jump to the approprate address for each custom function.
const u32 rrc_dvdf_jmp_to_custom_instrs[5][4] = {
    [RRC_DVDF_CONVERT_PATH_TO_ENTRYNUM] = RRC_PPC_BRANCH(0x81782e60),
    [RRC_DVDF_FAST_OPEN] = RRC_PPC_BRANCH(0x81782ee0),
    [RRC_DVDF_OPEN] = RRC_PPC_BRANCH(0x81782ea0),
    [RRC_DVDF_READ_PRIO] = RRC_PPC_BRANCH(0x81782f20),
    [RRC_DVDF_CLOSE] = RRC_PPC_BRANCH(0x81782f60)};

enum rrc_dvd_region rrc_region_char_to_region(char region)
{
    switch (region)
    {
    case 'P':
        return RRC_DVD_REGION_P;
    case 'E':
        return RRC_DVD_REGION_E;
    case 'J':
        return RRC_DVD_REGION_J;
    case 'K':
        return RRC_DVD_REGION_K;
    default:
        return -1;
    }
}

#endif
