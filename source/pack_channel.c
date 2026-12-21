/*
    pack_channel.c - the launcher installs its own channel on the Wii Menu (pack mode, RRC_PACK_CHANNEL in packs/<pack>.h)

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

#ifdef RRC_PACK_CHANNEL

/*
    The pack's zip has the launcher's channel for the Wii Menu (forwarder/, a WAD for a Wii and one for a Wii U, in RRC_PACK_CHANNEL_DIR).
    The settings menu's entry installs the one for this console, the way WAD managers do: through the system software's own installing
    calls (ES). Our WADs are signed the homebrew way, which a console's ES refuses unless two of its checks are switched off in its
    memory first, and only a program with hardware access may write there: the Homebrew Channel gives it to a program whose meta.xml
    asks for it (ahb_access). The launcher's first step is another IOS (main.c), which would end that access; so right before it, the
    IOS that runs is told to keep it for the next one (rrc_channel_keep_ahb). The checks are switched on again right after the install.
    Only the pack's own channel (RRC_PACK_CHANNEL_TITLE) is ever installed: a WAD of any other title is refused.

    The byte patterns are the ones homebrew installers have used for years (libruntimeiospatch and the tools before it); the code that
    looks for them is written anew here. Dolphin's IOS is emulated (nothing in memory to look through) and its ES takes no homebrew
    signature: there the entry only says how Dolphin installs a WAD itself.
*/

#include "pack_channel.h"
#include "wadfile.h"
#include "prompt.h"
#include "ui.h"
#include "console.h"
#include <gccore.h>
#include <ogc/machine/processor.h>
#include <ogc/es.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>

#define HW_AHBPROT 0x0D800064   /* all ones: the PowerPC has hardware access (IOS's memory, the registers below) */
#define MEM_PROT 0x0D8B420A     /* the memory controller's protection of IOS's part of MEM2 */
#define LT_CHIPREVID 0x0D8005A0 /* 0xCAFE in the upper half: a Wii U */
#define CHUNK 0x8000            /* what goes to ES at a time */
#define PLACES_MAX 4            /* more places of a pattern than this: not an IOS these were made for, and nothing is changed */

#ifdef RRC_TEST_INSTALL
#define say(...) rrc_test_print(__VA_ARGS__)
#else
#define say(...)
#endif

enum keep
{
    KEEP_NOT_TRIED,
    KEEP_NO_ACCESS, /* not started with hardware access: not from the Homebrew Channel, or by a launcher before ahb_access */
    KEEP_DOLPHIN,
    KEEP_NOT_FOUND, /* the running IOS hasn't the place: the access ends with the next IOS */
    KEEP_DONE,
};
static enum keep keep_result = KEEP_NOT_TRIED;

static const u8 es_set_ahbprot[] = {0x68, 0x5B, 0x22, 0xEC, 0x00, 0x52, 0x18, 0x9B, 0x68, 0x1B, 0x46, 0x98, 0x07, 0xDB}; /* +25: 1 */
static const u8 es_signature_check[] = {0x20, 0x07, 0x23, 0xA2};                                                 /* +1: 0 */
static const u8 es_signature_check_new[] = {0x20, 0x07, 0x4B, 0x0B};                                             /* +1: 0 */

struct undo
{
    u8 *where;
    u8 was;
};

static bool is_dolphin(void)
{
    s32 fd = IOS_Open("/dev/dolphin", IPC_OPEN_NONE);
    if (fd < 0)
        return false;
    IOS_Close(fd);
    return true;
}

static bool has_access(void)
{
    return read32(HW_AHBPROT) == 0xFFFFFFFF;
}

/* The memory controller lets the PowerPC write into IOS's part of MEM2 (with hardware access) */
static void allow_ios_memory(void)
{
    write32(MEM_PROT, read32(MEM_PROT) & 0x0000FFFF);
}

/* Every place of `find' in the running IOS's memory gets `value' `at' bytes from it, and `undo' what was there, to put back (room for
   PLACES_MAX). How many places were changed: none when there are more than PLACES_MAX, which no IOS these patterns are for has. */
static int patch_ios(const u8 *find, u32 size, u32 at, u8 value, struct undo *undo)
{
    u8 *from = (u8 *)*(vu32 *)0x80003134; /* where the IPC buffer ends: from there to MEM2's end it is IOS's */
    u8 *to = (u8 *)0x94000000;
    if ((u32)from < 0x93000000 || from >= to)
        return 0;
    DCInvalidateRange(from, to - from); /* what IOS has there, not what this processor's cache may still have */
    const uint8_t *places[PLACES_MAX];
    int count = rrc_find_places(from, to, find, size, at, places, PLACES_MAX);
    if (count > PLACES_MAX)
        return 0;
    for (int i = 0; i < count; i++)
    {
        undo[i].where = (u8 *)places[i] + at;
        undo[i].was = *undo[i].where;
        *undo[i].where = value;
        DCFlushRange((void *)((u32)undo[i].where & ~31), 32);
        ICInvalidateRange((void *)((u32)undo[i].where & ~31), 32);
    }
    return count;
}

static void undo_patches(const struct undo *undo, int count)
{
    for (int i = 0; i < count; i++)
    {
        *undo[i].where = undo[i].was;
        DCFlushRange((void *)((u32)undo[i].where & ~31), 32);
        ICInvalidateRange((void *)((u32)undo[i].where & ~31), 32);
    }
}

void rrc_channel_keep_ahb(void)
{
    if (!has_access())
        keep_result = KEEP_NO_ACCESS;
    else if (is_dolphin())
        keep_result = KEEP_DOLPHIN;
    else
    {
        struct undo places[PLACES_MAX]; /* (not put back: this IOS ends with the reload) */
        allow_ios_memory();
        keep_result = patch_ios(es_set_ahbprot, sizeof(es_set_ahbprot), 25, 0x01, places) > 0 ? KEEP_DONE : KEEP_NOT_FOUND;
    }
}

/* ---- what the card and the console have */

struct wad_file
{
    bool ok;
    char path[96];
    struct rrc_wad wad;
    u8 *tmd; /* the WAD's TMD (32-byte aligned) */
};

static struct
{
    bool dolphin, access, wii_u;
    bool installed, same; /* same: the installed channel is the card's (one of them, when the console's kind isn't known) */
    struct wad_file wad;  /* the one to install: the console's */
    char below[128];
} state;

static void free_wad(struct wad_file *file)
{
    free(file->tmd);
    memset(file, 0, sizeof(*file));
}

/* The WAD at `path', read as far as its TMD, if it is the pack's channel's */
static bool read_wad(const char *path, struct wad_file *file)
{
    free_wad(file);
    snprintf(file->path, sizeof(file->path), "%s", path);
    FILE *f = fopen(path, "rb");
    if (f == NULL)
        return false;
    u8 header[RRC_WAD_HEADER_SIZE];
    u8 *ticket = memalign(32, 0x2C0);
    bool ok = false;
    if (ticket != NULL && fseek(f, 0, SEEK_END) == 0)
    {
        long size = ftell(f);
        ok = size > 0 && fseek(f, 0, SEEK_SET) == 0 && fread(header, 1, sizeof(header), f) == sizeof(header) &&
             rrc_wad_read_header(header, (u32)size, &file->wad);
        if (ok)
        {
            file->tmd = memalign(32, (file->wad.tmd_size + 31) & ~31);
            ok = file->tmd != NULL && fseek(f, file->wad.tmd_offset, SEEK_SET) == 0 && fread(file->tmd, 1, file->wad.tmd_size, f) == file->wad.tmd_size &&
                 rrc_wad_read_tmd(file->tmd, &file->wad) && fseek(f, file->wad.ticket_offset, SEEK_SET) == 0 && fread(ticket, 1, 0x2A4, f) == 0x2A4;
        }
        ok = ok && file->wad.title_id == RRC_PACK_CHANNEL_TITLE && rrc_wad_ticket_title(ticket) == RRC_PACK_CHANNEL_TITLE;
    }
    free(ticket);
    fclose(f);
    if (!ok)
        free(file->tmd), file->tmd = NULL;
    file->ok = ok;
    say("CHANNEL: %s: %s\n", path, ok ? "the pack's channel" : "missing or not the pack's channel");
    return ok;
}

/* The installed channel's TMD (32-byte aligned, free() it), or NULL */
static u8 *installed_tmd(u32 *size)
{
    u32 n = 0;
    if (ES_GetStoredTMDSize(RRC_PACK_CHANNEL_TITLE, &n) < 0 || n == 0 || n > 0x4000)
        return NULL;
    u8 *tmd = memalign(32, (n + 31) & ~31);
    if (tmd != NULL && ES_GetStoredTMD(RRC_PACK_CHANNEL_TITLE, (signed_blob *)tmd, n) >= 0)
    {
        *size = n;
        return tmd;
    }
    free(tmd);
    return NULL;
}

void rrc_channel_check(struct rrc_channel_entry *entry)
{
    state.dolphin = is_dolphin();
#ifdef RRC_TEST_CHANNEL
    state.dolphin = false; /* a test: Dolphin goes the way of a console (its ES then refuses the homebrew signature) */
#endif
    state.access = has_access();
    state.wii_u = state.access && !is_dolphin() && (read32(LT_CHIPREVID) >> 16) == 0xCAFE;
    u32 size = 0;
    u8 *installed = installed_tmd(&size);
    state.installed = installed != NULL;
    state.same = false;
    if (state.access)
    {
        read_wad(state.wii_u ? "sd:" RRC_PACK_CHANNEL_DIR "/" RRC_PACK_CHANNEL_WAD_WIIU : "sd:" RRC_PACK_CHANNEL_DIR "/" RRC_PACK_CHANNEL_WAD_WII, &state.wad);
        state.same = installed != NULL && state.wad.ok && rrc_wad_same_contents(installed, size, state.wad.tmd, state.wad.wad.tmd_size);
    }
    else
    {
        /* which kind of console this is can't be read without the access: the installed one is the card's if it is either of them */
        static const char *const paths[] = {"sd:" RRC_PACK_CHANNEL_DIR "/" RRC_PACK_CHANNEL_WAD_WII, "sd:" RRC_PACK_CHANNEL_DIR "/" RRC_PACK_CHANNEL_WAD_WIIU};
        for (int i = 0; i < 2 && !state.same; i++)
            state.same = read_wad(paths[i], &state.wad) && installed != NULL && rrc_wad_same_contents(installed, size, state.wad.tmd, state.wad.wad.tmd_size);
    }
    free(installed);
    say("CHANNEL: Dolphin %d, access %d (kept: %d), Wii U %d, installed %d, the same as the card's %d, WAD on the card %d\n", state.dolphin,
        state.access, keep_result, state.wii_u, state.installed, state.same, state.wad.ok);

    const char *console = state.wii_u ? "Wii U" : "Wii";
    if (state.dolphin)
    {
        entry->value = "In Dolphin";
        snprintf(state.below, sizeof(state.below), "Dolphin installs a WAD itself (Tools)");
    }
    else if (state.installed && state.same)
    {
        entry->value = "Installed";
        snprintf(state.below, sizeof(state.below), "The same as the one on the SD card");
    }
    else if (!state.access)
    {
        entry->value = state.installed ? "Installed" : "Not installed";
        snprintf(state.below, sizeof(state.below), state.installed ? "Not the one on the SD card" : "Installed from the Homebrew Channel");
    }
    else if (!state.wad.ok)
    {
        entry->value = "Not on SD";
        snprintf(state.below, sizeof(state.below), "No WAD for this %s in sd:" RRC_PACK_CHANNEL_DIR, console);
    }
    else
    {
        entry->value = state.installed ? "Update" : "Install";
        snprintf(state.below, sizeof(state.below), "For this %s, from the SD card", console);
    }
    entry->below = state.below;
}

/* ---- the install */

static bool read_part(FILE *f, u32 offset, u32 size, u8 **out)
{
    *out = memalign(32, (size + 31) & ~31);
    return *out != NULL && fseek(f, offset, SEEK_SET) == 0 && fread(*out, 1, size, f) == size;
}

enum install_result
{
    INSTALL_DONE,
    INSTALL_NOT_DONE,  /* nothing on the Wii Menu changed (a ticket may have been taken: it alone shows nowhere) */
    INSTALL_DIFFERENT, /* installed, but what the console has is not the WAD's */
};

/* What went wrong goes to `why' */
static enum install_result install(const struct wad_file *file, char *why, size_t why_size)
{
    const struct rrc_wad *wad = &file->wad;
    FILE *f = fopen(file->path, "rb");
    u8 *certs = NULL, *ticket = NULL, *tmd = NULL, *chunk = memalign(32, CHUNK);
    if (f == NULL || chunk == NULL || !read_part(f, wad->cert_offset, wad->cert_size, &certs) || !read_part(f, wad->ticket_offset, wad->ticket_size, &ticket) ||
        !read_part(f, wad->tmd_offset, wad->tmd_size, &tmd) || memcmp(tmd, file->tmd, wad->tmd_size) != 0)
    {
        snprintf(why, why_size, "The WAD could not be read from the SD card.");
        free(certs), free(ticket), free(tmd), free(chunk);
        if (f != NULL)
            fclose(f);
        return INSTALL_NOT_DONE;
    }
    u64 total = 0, done = 0;
    for (int i = 0; i < wad->content_count; i++)
        total += wad->contents[i].stored;

    /* ES takes the homebrew signature while it installs this; afterwards the checks are as they were */
    struct undo undo_old[PLACES_MAX], undo_new[PLACES_MAX];
    int patched_old = 0, patched_new = 0;
    if (!state.dolphin && !is_dolphin())
    {
        allow_ios_memory();
        patched_old = patch_ios(es_signature_check, sizeof(es_signature_check), 1, 0x00, undo_old);
        patched_new = patch_ios(es_signature_check_new, sizeof(es_signature_check_new), 1, 0x00, undo_new);
    }
    say("CHANNEL: %d + %d places of the signature check switched off\n", patched_old, patched_new);

    rrc_ui_progress("the Wii Menu channel: getting ready\nKeep the console on until it is done.", 0);
    bool ok = false, started = false;
    s32 ret = ES_AddTicket((signed_blob *)ticket, wad->ticket_size, (signed_blob *)certs, wad->cert_size, NULL, 0);
    say("CHANNEL: ticket %d\n", ret);
    if (ret < 0)
        snprintf(why, why_size, "The system software did not take the channel's ticket (error %d).", ret);
    else
    {
        ret = ES_AddTitleStart((signed_blob *)tmd, wad->tmd_size, (signed_blob *)certs, wad->cert_size, NULL, 0);
        say("CHANNEL: title start %d\n", ret);
        if (ret < 0)
            snprintf(why, why_size, "The system software did not take the channel's title (error %d).", ret);
        else
        {
            started = true;
            ok = true;
            for (int i = 0; i < wad->content_count && ok; i++)
            {
                const struct rrc_wad_content *content = &wad->contents[i];
                s32 cfd = ES_AddContentStart(wad->title_id, content->id);
                if (cfd < 0 || fseek(f, content->offset, SEEK_SET) != 0)
                {
                    snprintf(why, why_size, "Part %d of the channel could not be started (error %d).", i + 1, cfd);
                    ok = false;
                    break;
                }
                for (u32 at = 0; at < content->stored && ok; at += CHUNK)
                {
                    u32 n = content->stored - at < CHUNK ? content->stored - at : CHUNK;
                    if (fread(chunk, 1, n, f) != n)
                    {
                        snprintf(why, why_size, "Part %d of the channel could not be read from the SD card.", i + 1);
                        ok = false;
                    }
                    else if ((ret = ES_AddContentData(cfd, chunk, n)) < 0)
                    {
                        snprintf(why, why_size, "Part %d of the channel was not taken (error %d).", i + 1, ret);
                        ok = false;
                    }
                    done += n;
                    rrc_ui_progress("the Wii Menu channel: installing\nKeep the console on until it is done.", (int)(done * 100 / total));
                }
                ret = ES_AddContentFinish(cfd);
                say("CHANNEL: part %d (%08x, %u bytes): %s, finish %d\n", i + 1, content->id, content->stored, ok ? "sent" : "NOT sent", ret);
                if (ok && ret < 0)
                {
                    snprintf(why, why_size, "Part %d of the channel did not check out (error %d).", i + 1, ret);
                    ok = false;
                }
            }
            if (ok)
            {
                ret = ES_AddTitleFinish();
                say("CHANNEL: title finish %d\n", ret);
                if (ret < 0)
                {
                    snprintf(why, why_size, "The system software did not finish the install (error %d).", ret);
                    ok = false;
                }
            }
        }
    }
    if (started && !ok)
        say("CHANNEL: cancel %d\n", ES_AddTitleCancel());
    undo_patches(undo_old, patched_old);
    undo_patches(undo_new, patched_new);
    free(certs), free(ticket), free(tmd), free(chunk);
    fclose(f);
    if (!ok)
        return INSTALL_NOT_DONE;

    /* what the console has now has to be the WAD's */
    u32 size = 0;
    u8 *now = installed_tmd(&size);
    bool same = now != NULL && rrc_wad_same_contents(now, size, file->tmd, wad->tmd_size);
    free(now);
    say("CHANNEL: read back: %s\n", same ? "the WAD's" : "NOT the WAD's");
    if (same)
        return INSTALL_DONE;
    snprintf(why, why_size, "The system software says it is installed, but what it has differs from the WAD.");
    return INSTALL_DIFFERENT;
}

static void message(void *xfb, char **lines, int count)
{
    rrc_prompt_1_option(xfb, lines, count, "OK");
}

void rrc_channel_on_press(void *xfb)
{
    if (state.dolphin)
    {
        char *lines[] = {"The channel in Dolphin", "", "Dolphin installs a channel's WAD itself (Tools, Install WAD), from the folder",
                         RRC_PACK_CHANNEL_FOLDER " of its SD card."};
        message(xfb, lines, 4);
        return;
    }
    if (!state.access)
    {
        char *installed[] = {"The channel is installed", "", "It is on this console's Wii Menu, and it is the one on the SD card."};
        char *other[] = {"Installing the channel", "",
                         "The launcher can install its channel only when it was started from the Homebrew Channel: there it may use what the install needs.",
                         "", "Start it from there, then come back to this entry."};
        if (state.installed && state.same)
            message(xfb, installed, 3);
        else
            message(xfb, other, 5);
        return;
    }
    if (!state.wad.ok)
    {
        char wanted[128];
        snprintf(wanted, sizeof(wanted), "sd:%s/%s", RRC_PACK_CHANNEL_DIR, state.wii_u ? RRC_PACK_CHANNEL_WAD_WIIU : RRC_PACK_CHANNEL_WAD_WII);
        char *lines[] = {"The channel's WAD is not on the SD card", "", "This console needs", wanted, "", "It comes with the pack's zip, in its wad folder."};
        message(xfb, lines, 6);
        return;
    }

    char *ask[] = {state.installed ? (state.same ? "Install the channel again?" : "Update the channel?") : "Install the channel?", "",
                   "The " RRC_PACK_LAUNCHER_NAME " channel goes on this console's Wii Menu. It starts the launcher from the SD card, as the Homebrew Channel does.",
                   "", "As for any channel that is not Nintendo's, it is wise to have Priiloader or BootMii on the console."};
    if (rrc_prompt_2_options(xfb, ask, 5, state.installed ? (state.same ? "Install again" : "Update") : "Install", "Cancel", RRC_PROMPT_RESULT_OK,
                             RRC_PROMPT_RESULT_CANCEL) != RRC_PROMPT_RESULT_OK)
        return;

    char why[160] = "";
    enum install_result result = install(&state.wad, why, sizeof(why));
    if (result == INSTALL_DONE)
    {
        char *lines[] = {"The channel is installed", "", "The " RRC_PACK_LAUNCHER_NAME " channel is on the Wii Menu now."};
        message(xfb, lines, 3);
    }
    else if (result == INSTALL_NOT_DONE)
    {
        char *lines[] = {"The channel was not installed", "", why, "", "The Wii Menu is as it was."};
        message(xfb, lines, 5);
    }
    else
    {
        char *lines[] = {"The install may not be whole", "", why, "", "Install it once more. If it is the same again, remove the channel in the Wii Menu's Data Management."};
        message(xfb, lines, 5);
    }
}

#endif
