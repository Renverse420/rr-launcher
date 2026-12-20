/*
    loader.c - main app loader and patcher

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

#include <gccore.h>
#include <stdio.h>
#include <string.h>
#include <wiiuse/wpad.h>
#include <ogc/conf.h>
#include <mxml.h>
#ifndef RRC_PACK_PULSAR
#include <wiisocket.h>
#endif

#include "../gui.h"
#include "binary_loader.h"
#include "riivo_patch_loader.h"
#include "loader_addrs.h"
#include "../prompt.h"
#include "game_dol_loader.h"
#include "../util.h"
#include "../di.h"
#include "loader.h"
#include "../res.h"
#include "../console.h"
#include "../exception.h"
#include <riivo.h>
#include "../util.h"
#include "../settingsfile.h"
#include "../versionutils.h"
#include <bitflags.h>
#include <packblock.h>
#include <version.h>
#include "../pack.h"
#include "../pack_install.h"

bool rrc_signature_written()
{
    return *((u32 *)RRC_SIGNATURE_ADDRESS) == RRC_SIGNATURE_VALUE;
}

/**
 * Patches the DVD functions in the game DOL to immediately jump to custom DVD functions implemented in runtime-ext.
 * Also allocates trampolines containing the first 4 overwritten instructions + backjump to the original function,
 * which is called when the custom function wants to call the original DVD function.
 */
static void patch_dvd_functions(struct rrc_dol *dol, char region)
{
    struct function_patch_entry
    {
        // Address of the function to patch.
        u32 addr;
        // Instructions to write at the end of the trampoline. This will jump back to the original DVD function + 16 (4 instructions).
        u32 backjmp_to_original[4];
        // Instructions to overwrite the start of the original DVD function with. This will jump to the custom function.
        u32 jmp_to_custom[4];
    };

    enum rrc_dvd_region rg = rrc_region_char_to_region(region);
    if (rg == -1)
    {
        char e[64];
        snprintf(e, sizeof(e), "Unsupported region %c", region);
        struct rrc_result res = rrc_result_create_error_errno(ENOTSUP, e);
        rrc_result_error_check_error_fatal(res);
    }

    // We need to hack around the fact you can't assign to arrays unless the rhs is a constant
#define ADD_ENTRY(idx, fn)                                                         \
    struct function_patch_entry e##idx = {.addr = (*rrc_dvdf_region_addrs)[fn],    \
                                          .backjmp_to_original = {},               \
                                          .jmp_to_custom = {}};                    \
    memcpy(e##idx.backjmp_to_original, (*rrc_dvdf_region_backjmp_instrs)[fn], 16); \
    memcpy(e##idx.jmp_to_custom, rrc_dvdf_jmp_to_custom_instrs[fn], 16);           \
    entries[idx] = e##idx;

    const u32(*rrc_dvdf_region_addrs)[5] = &rrc_dvdf_addrs[(u32)rg];
    const u32(*rrc_dvdf_region_backjmp_instrs)[5][4] = &rrc_dvdf_backjmp_instrs[(u32)rg];

    struct function_patch_entry entries[5] = {};
    ADD_ENTRY(0, RRC_DVDF_CONVERT_PATH_TO_ENTRYNUM)
    ADD_ENTRY(1, RRC_DVDF_FAST_OPEN)
    ADD_ENTRY(2, RRC_DVDF_OPEN)
    ADD_ENTRY(3, RRC_DVDF_READ_PRIO)
    ADD_ENTRY(4, RRC_DVDF_CLOSE)

    for (int i = 0; i < sizeof(entries) / sizeof(struct function_patch_entry); i++)
    {
        struct function_patch_entry entry = entries[i];
        if (entry.addr == 0)
            continue;

        u32 section_index;
        void *virt_addr;
        if (!rrc_binary_find_section_by_addr(dol, entry.addr, &virt_addr, &section_index))
        {
            RRC_FATAL("Address to patch %x is not part of any game section", entry.addr);
        }

        // 32 bytes (4 instructions for the backjmp + 4 overwritten instructions restored) per patched function.
        // This is the start of the trampoline.
        u32 *hooked_addr = (u32 *)(RRC_TRAMPOLINE_START + (i * 32));
        RRC_ASSERT((u32)hooked_addr < RRC_SIGNATURE_ADDRESS, "Trampoline address overlaps with signature address");

        // Prepare the trampoline: copy the first 4 instructions of the original function that we're about to overwrite to the start,
        // and append the `backjmp_to_original` instructions.
        memcpy(hooked_addr, virt_addr, 16);
        memcpy(hooked_addr + 4, entry.backjmp_to_original, 16);
        rrc_invalidate_cache(hooked_addr, 32);

        // Overwrite the original function with a jump to the custom DVD function.
        memcpy(virt_addr, entry.jmp_to_custom, 16);
        rrc_invalidate_cache(virt_addr, 16);
    }
}

typedef void (*ic_invalidate_range_t)(void *, u32);
typedef ic_invalidate_range_t dc_flush_range_t;
typedef void (*patch_dol_func_t)(struct rrc_dol *, struct rrc_riivo_memory_patch *, int, ic_invalidate_range_t, dc_flush_range_t);

/**
 * Wrapper function around `patch_dol` that sets up the stack pointer to a safe location (workaround for missing support for __attribute__((naked))).
 */
void patch_dol_helper(
    /* r3 */ struct rrc_dol *dol,
    /* r4 */ struct rrc_riivo_memory_patch *mem_patches,
    /* r5 */ int mem_patch_count,
    /* r6 */ void (*ic_invalidate_range)(void *, u32),
    /* r7 */ void (*dc_flush_range)(void *, u32),
    /* r8 */ patch_dol_func_t);

asm("patch_dol_helper:\n"
    // Adjust the stack pointer to 0x808ffa00 (arbitrary, temporary, random safe address not used by game sections)
    // so we don't overwrite local variables while copying sections.
    "lis 9, -32625\n"
    "ori 9, 9, 64000\n"
    "mr 1,9\n"
    // Jump to the function in r8 (patch_dol). All other arguments are already in the right registers (r3-r7).
    "mtctr 8\n"
    "bctrl\n");

/**
 * The two cache routines that patch_dol calls through pointers once it has been copied to the safe address space.
 * They are copied there too, so they must not reach for anything by a relative branch: libogc's own ICInvalidateRange and
 * DCFlushRange were copied here before, but since libogc 3 DCFlushRange is a wrapper that calls another function.
 * Each is shorter than the 64 bytes that get copied. r3 = address, r4 = length.
 */
void rrc_pic_dc_flush_range(void *addr, u32 size);
void rrc_pic_ic_invalidate_range(void *addr, u32 size);

asm(".pushsection .text\n"
    ".balign 4\n"
    "rrc_pic_dc_flush_range:\n"
    "cmplwi 4, 0\n"
    "beqlr\n"
    "clrlwi 5, 3, 27\n"
    "add 4, 4, 5\n"
    "addi 4, 4, 31\n"
    "srwi 4, 4, 5\n"
    "mtctr 4\n"
    "1: dcbf 0, 3\n"
    "addi 3, 3, 32\n"
    "bdnz 1b\n"
    "sync\n"
    "blr\n"
    ".balign 4\n"
    "rrc_pic_ic_invalidate_range:\n"
    "cmplwi 4, 0\n"
    "beqlr\n"
    "clrlwi 5, 3, 27\n"
    "add 4, 4, 5\n"
    "addi 4, 4, 31\n"
    "srwi 4, 4, 5\n"
    "mtctr 4\n"
    "1: icbi 0, 3\n"
    "addi 3, 3, 32\n"
    "bdnz 1b\n"
    "sync\n"
    "isync\n"
    "blr\n"
    ".space 64\n"
    ".popsection\n");

/**
 * Copies `patch_dol` to the safe address space so that it doesn't overwrite itself, and with it the two cache routines,
 * which it can't reference and gets as function pointers. See the comment in game_dol_loader.c.
 */
static patch_dol_func_t place_patch_dol(ic_invalidate_range_t *ic_invalidate_range, dc_flush_range_t *dc_flush_range)
{
    patch_dol_func_t patch_copy = (void *)RRC_PATCH_COPY_ADDRESS;

    memcpy(patch_copy, patch_dol, PATCH_DOL_LEN);
    DCFlushRange(patch_copy, align_up(PATCH_DOL_LEN, 32));
    ICInvalidateRange(patch_copy, align_up(PATCH_DOL_LEN, 32));

    *ic_invalidate_range = (ic_invalidate_range_t)align_up(RRC_PATCH_COPY_ADDRESS + PATCH_DOL_LEN, 32);
    memcpy(*ic_invalidate_range, rrc_pic_ic_invalidate_range, 64);
    DCFlushRange(*ic_invalidate_range, 64);
    ICInvalidateRange(*ic_invalidate_range, 64);

    *dc_flush_range = (dc_flush_range_t)align_up(RRC_PATCH_COPY_ADDRESS + PATCH_DOL_LEN + 64, 32);
    memcpy(*dc_flush_range, rrc_pic_dc_flush_range, 64);
    DCFlushRange(*dc_flush_range, 64);
    ICInvalidateRange(*dc_flush_range, 64);

    return patch_copy;
}

#ifdef RRC_PACK_APP_DOL
/*
    The launcher's own program, read from the SD card and started in the place of the one that runs: after an install has
    replaced the launcher's files (pack_install.c), the running program is the old one and the files it would load next
    are the new one's. The same routine that puts the game's program in place does it, with the program's file kept far
    above everything it writes to.

    The new program gets this one's arguments and `extra' (RRC_PACK_AGAIN_ARGUMENT), the way the Homebrew Channel passes
    arguments: libogc's start code has the word "_arg" behind its first instruction and then a struct that the starting
    side fills in. That is done as three "memory patches", which the routine applies once the program is in place.

    Returns only if the program can't be started (then nothing has been shut down yet).
*/
#define _RRC_OWN_DOL_ADDRESS 0x80A00000
#define _RRC_OWN_DOL_MAX 0x200000
#define _RRC_OWN_LOWEST 0x80003400  /* where homebrew programs begin */
#define _RRC_OWN_HIGHEST 0x808F0000 /* below the routine's stack and the routine itself */
#define _RRC_ARGV_MAGIC 0x5F617267  /* "_arg" */

void rrc_loader_start_launcher(int argc, char **argv, const char *extra)
{
    // The file is read to a place far above this program's own memory (which grows up from the program's end) and far
    // below what it has taken from the top (the screen). Were that ever not so, the program is not started from here.
    if ((u32)SYS_GetArena1Lo() > _RRC_OWN_HIGHEST || (u32)SYS_GetArena1Hi() < _RRC_OWN_DOL_ADDRESS + _RRC_OWN_DOL_MAX + 0x10000)
        return;

    struct rrc_dol *dol = (struct rrc_dol *)_RRC_OWN_DOL_ADDRESS;
    FILE *file = fopen(RRC_PACK_APP_DOL, "rb");
    if (file == NULL)
        return;
    u32 size = fread(dol, 1, _RRC_OWN_DOL_MAX, file);
    bool is_whole = fgetc(file) == EOF;
    fclose(file);
    if (!is_whole || size < 0x100)
        return;

    bool has_entry = false;
    for (int i = 0; i < RRC_DOL_SECTION_COUNT; i++)
    {
        u32 at = dol->section[i], to = dol->section_addr[i], length = dol->section_size[i];
        if (length == 0)
            continue;
        if (at < 0x100 || at > size || length > size - at || to < _RRC_OWN_LOWEST || to > _RRC_OWN_HIGHEST || length > _RRC_OWN_HIGHEST - to)
            return;
        if (dol->entry_point >= to && dol->entry_point - to < length)
            has_entry = true;
    }
    if (!has_entry || dol->bss_addr < _RRC_OWN_LOWEST || dol->bss_addr > _RRC_OWN_HIGHEST || dol->bss_size > _RRC_OWN_HIGHEST - dol->bss_addr)
        return;

    char *line = (char *)dol + align_up(size, 32);
    u32 line_length = snprintf(line, 128, "sd:%s", RRC_PACK_APP_DOL) + 1;
    // this program's own arguments (not its path, and `extra' only once), then `extra'
    for (int i = 1; i <= (argc > 1 ? argc : 1); i++)
    {
        const char *argument = i < argc ? argv[i] : extra;
        if (argument == NULL || (i < argc && strcmp(argument, extra) == 0) || line_length + strlen(argument) + 1 > 512)
            continue;
        strcpy(line + line_length, argument);
        line_length += strlen(argument) + 1;
    }

    struct rrc_riivo_memory_patch *patches = (struct rrc_riivo_memory_patch *)align_up((u32)line + line_length, 32);
    int patch_count = 0;
    void *marker;
    u32 marker_section;
    if (rrc_binary_find_section_by_addr(dol, dol->entry_point + 4, &marker, &marker_section) && *(u32 *)marker == _RRC_ARGV_MAGIC)
    {
        const u32 values[3] = {_RRC_ARGV_MAGIC, (u32)line, line_length};
        for (int i = 0; i < 3; i++)
        {
            patches[i].addr = dol->entry_point + 8 + i * 4;
            patches[i].value = values[i];
            patches[i].original = 0;
            patches[i].original_init = false;
        }
        patch_count = 3;
    }
    DCFlushRange(dol, align_up((u32)(patches + 3) - (u32)dol, 32));
#ifdef RRC_TEST_INSTALL
    rrc_test_print("LAUNCHER: starting %s anew: %u bytes, %d arguments' patches, this program's memory %p to %p\n", RRC_PACK_APP_DOL, (unsigned)size, patch_count,
                   SYS_GetArena1Lo(), SYS_GetArena1Hi());
#endif

#ifdef RRC_PACK_UI
    // The new program may be longer than this one and then lies where this one's picture is. (Before the game's start
    // rrc_gui_video_fix does this.)
    VIDEO_SetBlack(true);
    VIDEO_Flush();
    VIDEO_WaitVSync();
#endif

    // From here on as before the game's start: nothing of this program's is of use any more. The Wii Remotes first, as
    // main does before it starts the game: left running, their part of the system's shutdown waits for an answer that
    // can no longer come once the files below are closed.
    WPAD_Shutdown();
    __IOS_ShutdownSubsystems();
#ifdef RRC_TEST_INSTALL
    rrc_test_print("LAUNCHER: subsystems down\n");
#endif
    for (u32 i = 0; i < 32; i++)
    {
        IOS_Close(i);
    }
#ifdef RRC_TEST_INSTALL
    rrc_test_print("LAUNCHER: files closed\n");
#endif
    IRQ_Disable();
    SYS_ResetSystem(SYS_SHUTDOWN, 0, 0);
#ifdef RRC_TEST_INSTALL
    rrc_test_print("LAUNCHER: system reset done\n");
#endif

    ic_invalidate_range_t ic_invalidate_range;
    dc_flush_range_t dc_flush_range;
    patch_dol_func_t patch_copy = place_patch_dol(&ic_invalidate_range, &dc_flush_range);
#ifdef RRC_TEST_INSTALL
    rrc_test_print("LAUNCHER: routine in place, entry %08x, bss %08x + %x\n", (unsigned)dol->entry_point, (unsigned)dol->bss_addr, (unsigned)dol->bss_size);
#endif
    patch_dol_helper(dol, patches, patch_count, ic_invalidate_range, dc_flush_range, patch_copy);
}
#endif

void rrc_loader_load(struct rrc_dol *dol, struct rrc_settingsfile *settings, void *bi2_dest, u32 mem1_hi, u32 mem2_hi, char region)
{

    struct rrc_result res;

    // runtime-ext needs to be loaded before parsing riivo patches, as it writes to a static.
    // All errors that happen here are fatal; we can't boot the game without knowing the patches or having the patched DVD functions.
    rrc_con_update("Load Runtime Extensions", 70);
    rrc_binary_load_runtime_ext(region);

    struct rrc_version *runtime_ext_internal_version = (struct rrc_version *)RRC_RUNTIME_EXT_INTERNAL_VERSION;
    if (!rrc_version_equals(runtime_ext_internal_version, &RRC_INTERNAL_VERSION))
    {
#ifdef RRC_PACK_PULSAR
        struct rrc_result err = rrc_result_create_error_version_mismatch("The runtime-ext files in sd:/" RRC_RETRO_REWIND_CHANNEL_DIR "\n"
                                                                         "are from another version of the launcher.\n\n"
                                                                         "Copy the whole launcher zip to the SD card again.");
#else
        struct rrc_result err = rrc_result_create_error_version_mismatch("runtime-ext version does not match channel\n"
                                                                         "version!\n\n"
                                                                         "Consider manually updating the channel at this time,\n"
                                                                         "or join our discord if you need further help:\n"
                                                                         "https://discord.gg/retrorewind");
#endif
        rrc_result_error_check_error_fatal(err);
        return;
    }

    rrc_con_update("Load Patch Information", 80);
    struct parse_riivo_output riivo_out;
    res = rrc_riivo_patch_loader_parse(settings, &mem1_hi, &mem2_hi, dol, &riivo_out);
    rrc_result_error_check_error_fatal(res);

#ifdef RRC_PACK_PULSAR
    // Texts for the game (packblock.h) have to lie above the game's memory, like the patch tables: this program's own
    // memory, its string constants included, is the game's in a moment.
    static const char app_dol[] = RRC_PACK_APP_DOL;
    static const char restart_note[] = RRC_PACK_RESTART_NOTE;
    mem1_hi -= sizeof(app_dol);
    const char *block_launcher_dol = memcpy((void *)mem1_hi, app_dol, sizeof(app_dol));
    mem1_hi -= sizeof(restart_note);
    const char *block_restart_note = memcpy((void *)mem1_hi, restart_note, sizeof(restart_note));
#endif

    rrc_con_update("Patch DVD Functions", 85);
    patch_dvd_functions(dol, region);
    res = rrc_binary_load_pulsar_loader(dol, riivo_out.loader_pul_dest);
    rrc_result_error_check_error_fatal(res);

    rrc_gui_video_fix(region);

    rrc_con_update("Final Preparations", 90);
#ifndef RRC_PACK_PULSAR
    wiisocket_deinit();
#endif

    __IOS_ShutdownSubsystems();
    for (u32 i = 0; i < 32; i++)
    {
        IOS_Close(i);
    }

    IRQ_Disable();

    SYS_ResetSystem(SYS_SHUTDOWN, 0, 0);

    // Addresses are taken from <https://wiibrew.org/wiki/Memory_map> for the most part.

    *(u32 *)0xCD006C00 = 0x00000000;              // Reset `AI_CONTROL` to fix audio
    *(u32 *)0x80000034 = 0;                       // Arena High
    *(u32 *)0x800000EC = 0x81800000;              // Dev Debugger Monitor Address
    *(u32 *)0x800000F0 = 0x01800000;              // Simulated Memory Size
    *(u32 *)0x800000F4 = (u32)bi2_dest;           // Pointer to bi2
    *(u32 *)0x800000F8 = 0x0E7BE2C0;              // Console Bus Speed
    *(u32 *)0x800000FC = 0x2B73A840;              // Console CPU Speed
    *(u32 *)0x80003110 = align_down(mem1_hi, 32); // MEM1 Arena End
    *(u32 *)0x80003124 = 0x90000800;              // Usable MEM2 Start
    *(u32 *)0x80003128 = align_down(mem2_hi, 32); // Usable MEM2 End
    *(u32 *)0x80003180 = *(u32 *)(0x80000000);    // Game ID
    *(u32 *)0x80003188 = *(u32 *)(0x80003140);    // Minimum IOS Version

    if (*(u32 *)((u32)bi2_dest + 0x30) == 0x7ED40000)
    {
        *(u8 *)0x8000319C = 0x81; // Disc is dual layer
    }
    else
    {
        *(u8 *)0x8000319C = 0x80; // Disc is single layer
    }
    ICInvalidateRange((void *)0x80000000, 0x3400);
    DCFlushRange((void *)0x80000000, 0x01800000);

    // Signature, used by Pulsar to tell that we've loaded via the new channel instead of Riivolution.
    *(u32 *)RRC_SIGNATURE_ADDRESS = RRC_SIGNATURE_VALUE;
    *(u32 *)RRC_RUNTIME_EXT_ABI_VERSION_ADDRESS = RRC_RUNTIME_EXT_ABI_VERSION;

    u8 bitflags = 0;
    if (settings->separate_savegame)
        bitflags |= RRC_BITFLAGS_SAVEGAME;
    switch (settings->my_stuff)
    {
    case RRC_SETTINGSFILE_MY_STUFF_CTGP:
        bitflags |= RRC_BITFLAGS_MY_STUFF_CTGP;
        break;
    case RRC_SETTINGSFILE_MY_STUFF_RR:
        bitflags |= RRC_BITFLAGS_MY_STUFF_RR;
        break;
    case RRC_SETTINGSFILE_MY_STUFF_CTGP_MUSIC:
        bitflags |= RRC_BITFLAGS_MY_STUFF_CTGP_MUSIC;
        break;
    case RRC_SETTINGSFILE_MY_STUFF_RR_MUSIC:
        bitflags |= RRC_BITFLAGS_MY_STUFF_RR_MUSIC;
        break;
    }

    *(u8 *)RRC_RR_BITFLAGS = bitflags;
    rrc_invalidate_cache((void *)RRC_SIGNATURE_ADDRESS, 5);

#ifdef RRC_PACK_PULSAR
    // What a pack other than Retro Rewind is told (packblock.h). Its code takes the launcher's way only with this block there.
    struct rrc_pack_block *pack_block = (struct rrc_pack_block *)RRC_PACK_BLOCK_ADDRESS;
    memset(pack_block, 0, sizeof(struct rrc_pack_block));
    pack_block->magic = RRC_PACK_BLOCK_MAGIC;
    pack_block->version = RRC_PACK_BLOCK_VERSION;
    pack_block->save_folder = riivo_out.save_folder;
    pack_block->flags = rrc_pack_is_restart ? RRC_PACK_FLAG_RESTARTED : 0;
    pack_block->launcher_dol = block_launcher_dol;
    pack_block->restart_note = block_restart_note;
    pack_block->features = RRC_PACK_FEATURE_FREE;
#ifdef RRC_PACK_INSTALLS
    pack_block->features |= RRC_PACK_FEATURE_INSTALL | RRC_PACK_FEATURE_SELF;
#endif
    pack_block->launcher_version = (_RRC_INTERNAL_VERSION_MAJOR << 16) | (_RRC_INTERNAL_VERSION_MINOR << 8) | _RRC_INTERNAL_VERSION_PATCH;
    rrc_invalidate_cache((void *)pack_block, sizeof(struct rrc_pack_block));
#endif

    // The last step is to copy the sections from the safe space to where they actually need to be.
    // This requires copying the function itself to the safe address space so we don't overwrite ourselves.
    // It also needs to call `DCFlushRange` but cannot reference it in the function, so we copy it and pass it as a function pointer.
    // See patch.c comment for a more detailed explanation.

    ic_invalidate_range_t ic_invalidate_range;
    dc_flush_range_t dc_flush_range;
    patch_dol_func_t patch_copy = place_patch_dol(&ic_invalidate_range, &dc_flush_range);

    patch_dol_helper(
        dol,
        riivo_out.mem_patches,
        riivo_out.mem_patches_count,
        ic_invalidate_range,
        dc_flush_range,
        patch_copy);
}
