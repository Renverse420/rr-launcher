/*
    pack_install.c - installing an update that the pack's game has downloaded (pack mode, see shared/packinstall.h)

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

#include "pack_install.h"

#ifdef RRC_PACK_INSTALLS

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <errno.h>
#include <dirent.h>
#include <sys/stat.h>
#include <gccore.h>

#include <packinstall.h>
#include "sha256.h"
#include "console.h"
#include "prompt.h"
#include "pack.h"
#include "sd.h"
#include "util.h"

/*
    The order of things, and why a cut (power, Reset, a card pulled out) at any point is safe:

    1. Nothing of the pack is touched until every stored file has been checked against its name (the start of its SHA-256)
       and every file that has to be taken out of a stored one lies complete, read back, in New/. Only then Commit.pul is made.
    2. With Commit.pul there, the ops are carried out by renames alone: the old file to Old/, the new one into place. Each op
       looks at what is there, so the whole pass can be run again from the top. The game is not started in between: a start
       with Commit.pul there finishes the pass first.
    3. Trial.pul marks the pass as done. From then on each start without the game's Good.pul is counted, and after
       RRC_INSTALL_MAX_STARTS the same ops are undone from Old/, again by renames that can be repeated (Undo.pul). While
       the menu waits for the player the count is taken back (rrc_pack_install_menu).
    4. The list itself is never written to. Deleting it is what ends an install, whichever way it went; whatever is still
       lying around then is removed at the next start.

    A cut in the middle of one rename is its own case ("two names, one file" below). The pack's files that are not part of
    the update are never opened for writing. If the card stops taking writes while the pack is half one beta and half the
    other, the launcher says so and ends without starting the game: the next start goes on from the markers.
*/

#define UPD RRC_PACK_UPDATE_DIR
#define COPY_BUFFER 0x10000
#define PATH_MAX_LENGTH 192

struct install
{
    struct rrc_install_header *head;
    struct rrc_install_source *sources;
    struct rrc_install_op *ops;
    u8 *buffer;
    void *xfb;
    char action[128];
    u64 work_total;
    u64 work_done;
    int shown_percent;
    int moves;             /* files put somewhere or removed in this run */
    bool launcher_changed; /* some of them the launcher's own */
};

/* The marker this start was counted with (RRC_INSTALL_START_FILE); empty: it wasn't */
static char start_marker[16] = "";

/* The install at hand, for the helpers that only know paths (one at a time: rrc_pack_install_pending) */
static struct install *current = NULL;

#ifdef RRC_TEST_INSTALL
/* A test build. /<launcher's folder>/.teststop has two numbers: after how many steps the launcher ends, as if it had been
   cut off (0: never), and which of its moves is cut in the middle (0: none): then the file is there under both names, as
   a rename leaves it that was cut between its two writes (here as a second file: the test can't make two names of one). */
static int test_stop_after = -1;
static int test_cut_move = 0;
static int test_steps = 0;
static int test_moves = 0;
static void test_read(void)
{
    if (test_stop_after >= 0)
        return;
    test_stop_after = 0;
    FILE *file = fopen("/" RRC_RETRO_REWIND_CHANNEL_DIR "/.teststop", "r");
    if (file != NULL)
    {
        if (fscanf(file, "%d %d", &test_stop_after, &test_cut_move) < 1)
            test_stop_after = 0;
        fclose(file);
    }
}
static void test_step(const char *what)
{
    test_read();
    test_steps++;
    rrc_test_print("INSTALL STEP %d: %s\n", test_steps, what);
    if (test_stop_after != 0 && test_steps == test_stop_after)
    {
        rrc_test_print("INSTALL: stopped by the test after step %d\n", test_steps);
        exit(0);
    }
}
#else
#define test_step(what) ((void)0)
#endif

/* ---------------- small file helpers ---------------- */

static bool path_exists(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0;
}

static bool get_file_size(const char *path, u32 *size)
{
    struct stat st;
    if (stat(path, &st) != 0 || S_ISDIR(st.st_mode))
        return false;
    *size = (u32)st.st_size;
    return true;
}

static bool make_empty_file(const char *path)
{
    FILE *file = fopen(path, "wb");
    if (file == NULL)
        return false;
    return fclose(file) == 0;
}

/* Makes the folders of a file's path, one after the other. One that is there already is fine. */
static void make_parents(const char *path)
{
    char folder[PATH_MAX_LENGTH];
    int length = snprintf(folder, sizeof(folder), "%s", path);
    if (length <= 0 || length >= (int)sizeof(folder))
        return;
    for (int i = 1; i < length; i++)
    {
        if (folder[i] != '/')
            continue;
        folder[i] = '\0';
        mkdir(folder, 0777);
        folder[i] = '/';
    }
}

static void upd_path(char *out, const char *name)
{
    snprintf(out, PATH_MAX_LENGTH, UPD "/%s", name);
}

static void op_path(char *out, const char *folder, int index, const char *suffix)
{
    snprintf(out, PATH_MAX_LENGTH, UPD "/%s/%04x%s", folder, index, suffix);
}

static bool marker_exists(const char *name)
{
    char path[PATH_MAX_LENGTH];
    upd_path(path, name);
    return path_exists(path);
}

static bool marker_make(const char *name)
{
    char path[PATH_MAX_LENGTH];
    upd_path(path, name);
    return make_empty_file(path);
}

static void marker_remove(const char *name)
{
    char path[PATH_MAX_LENGTH];
    upd_path(path, name);
    remove(path);
}

/* Empties one of the update folder's own folders (New, Old) and removes it */
static void remove_folder(const char *name)
{
    char folder[PATH_MAX_LENGTH];
    upd_path(folder, name);
    DIR *dir = opendir(folder);
    if (dir == NULL)
        return;
    /* (the names first: removing while reading a folder is not something every file system library likes) */
    char (*names)[16] = malloc(16 * (RRC_INSTALL_MAX_OPS * 2));
    int count = 0;
    struct dirent *entry;
    while (names != NULL && (entry = readdir(dir)) != NULL && count < RRC_INSTALL_MAX_OPS * 2)
    {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0 || strlen(entry->d_name) >= 16)
            continue;
        strcpy(names[count++], entry->d_name);
    }
    closedir(dir);
    for (int i = 0; i < count; i++)
    {
        char path[PATH_MAX_LENGTH];
        snprintf(path, sizeof(path), "%s/%s", folder, names[i]);
        remove(path);
    }
    free(names);
    rmdir(folder);
}

/* The same for a folder that has to be out of the way before its name is used again. A file in it that the card won't
   delete (one that a PC marked read-only: it can be moved, not removed) is no reason to stop: the folder then gets another
   name and stays behind. */
static bool clear_folder(const char *name)
{
    char folder[PATH_MAX_LENGTH];
    upd_path(folder, name);
    remove_folder(name);
    if (!path_exists(folder))
        return true;
    for (int n = 1; n < 100; n++)
    {
        char aside[PATH_MAX_LENGTH];
        snprintf(aside, sizeof(aside), "%s.%d", folder, n);
        if (!path_exists(aside) && rename(folder, aside) == 0)
            return true;
    }
    return false;
}

/* ---------------- the screen ---------------- */

static void show(struct install *in, bool force)
{
    int percent = in->work_total == 0 ? 0 : (int)((in->work_done * 100) / in->work_total);
    if (percent > 100)
        percent = 100;
    if (!force && percent == in->shown_percent)
        return;
    in->shown_percent = percent;
    rrc_con_update(in->action, percent);
}

static void set_action(struct install *in, const char *what)
{
    snprintf(in->action, sizeof(in->action), "%s: %s", in->head->name, what);
    show(in, true);
}

static void add_work(struct install *in, u32 amount)
{
    in->work_done += amount;
    show(in, false);
}

static void tell(struct install *in, const char *line1, const char *line2, const char *line3)
{
#ifdef RRC_TEST_INSTALL
    /* (a test build has nobody to press a button) */
    rrc_test_print("INSTALL TELLS: %s | %s | %s\n", line1, line2, line3);
#else
    char *lines[] = {(char *)line1, "", (char *)line2, (char *)line3};
    rrc_prompt_1_option(in->xfb, lines, 4, "OK");
    rrc_con_clear(true);
#endif
}

/* The pack is partly one beta and partly the other, and the card takes no more writes. The game is not started like that:
   the markers are all still there, and the next start of the launcher goes on from them. */
static void stuck(struct install *in)
{
    tell(in, "An update is only partly installed, and the SD card", "can't be written to right now. Check the card (its lock", "switch), then start the launcher again: it goes on.");
#ifdef RRC_TEST_INSTALL
    rrc_test_print("INSTALL: stuck, the launcher ends\n");
#endif
    exit(0);
}

/* ---------------- reading and checking ---------------- */

static bool hash_part(struct install *in, const char *path, u32 offset, u32 size, u8 digest[RRC_SHA256_SIZE], bool counts)
{
    FILE *file = fopen(path, "rb");
    if (file == NULL)
        return false;
    bool ok = offset == 0 || fseek(file, offset, SEEK_SET) == 0;
    struct rrc_sha256 sha;
    rrc_sha256_init(&sha);
    u32 left = size;
    while (ok && left != 0)
    {
        u32 n = left < COPY_BUFFER ? left : COPY_BUFFER;
        if (fread(in->buffer, 1, n, file) != n)
            ok = false;
        else
        {
            rrc_sha256_update(&sha, in->buffer, n);
            left -= n;
            if (counts)
                add_work(in, n);
        }
    }
    fclose(file);
    rrc_sha256_final(&sha, digest);
    return ok;
}

/* 1: both are there with the same bytes. 0: not. -1: they can't be read. */
static int same_content(struct install *in, const char *a, const char *b)
{
    u32 size_a, size_b;
    if (!get_file_size(a, &size_a) || !get_file_size(b, &size_b) || size_a != size_b)
        return 0;
    FILE *file_a = fopen(a, "rb");
    FILE *file_b = file_a != NULL ? fopen(b, "rb") : NULL;
    int result = file_b != NULL ? 1 : -1;
    const u32 half = COPY_BUFFER / 2;
    u32 left = size_a;
    while (result == 1 && left != 0)
    {
        u32 n = left < half ? left : half;
        if (fread(in->buffer, 1, n, file_a) != n || fread(in->buffer + half, 1, n, file_b) != n)
            result = -1;
        else if (memcmp(in->buffer, in->buffer + half, n) != 0)
            result = 0;
        left -= n;
    }
    if (file_a != NULL)
        fclose(file_a);
    if (file_b != NULL)
        fclose(file_b);
    return result;
}

/* A new file with the bytes of another one, read back and compared. One that was there under that name goes first. */
static bool copy_file(struct install *in, const char *from, const char *to)
{
    u32 size;
    if (!get_file_size(from, &size))
        return false;
    remove(to);
    FILE *src = fopen(from, "rb");
    FILE *dst = src != NULL ? fopen(to, "wb") : NULL;
    bool ok = dst != NULL;
    u32 left = size;
    while (ok && left != 0)
    {
        u32 n = left < COPY_BUFFER ? left : COPY_BUFFER;
        if (fread(in->buffer, 1, n, src) != n || fwrite(in->buffer, 1, n, dst) != n)
            ok = false;
        left -= n;
    }
    if (src != NULL)
        fclose(src);
    if (dst != NULL && fclose(dst) != 0)
        ok = false;
    if (ok && same_content(in, from, to) != 1)
        ok = false;
    if (!ok)
        remove(to);
    return ok;
}

/* A stored file's name is the first 12 hex digits of its SHA-256 */
static bool name_fits(const char *name, const u8 *digest)
{
    char expected[16];
    snprintf(expected, sizeof(expected), "%02x%02x%02x%02x%02x%02x", digest[0], digest[1], digest[2], digest[3], digest[4], digest[5]);
    return strcasecmp(name, expected) == 0;
}

static bool is_plain_name(const char *name)
{
    int length = strnlen(name, 16);
    if (length == 0 || length >= 16)
        return false;
    for (int i = 0; i < length; i++)
    {
        char c = name[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' || c == '_'))
            return false;
    }
    return name[0] != '.';
}

/* The launcher's own program on the card */
static bool is_launcher_program(const char *path)
{
    return strcasecmp(path, RRC_PACK_APP_DOL) == 0;
}

/* One of the launcher's own files: right in its folder of apps (where its program is) or in its own folder, and none
   of those it writes itself (their names begin with a dot; and the accepted terms) */
static bool is_launcher_file(const char *path)
{
    static const char program[] = RRC_PACK_APP_DOL;
    static const char own[] = "/" RRC_RETRO_REWIND_CHANNEL_DIR "/";
    const char *name = NULL;
    const char *slash = strrchr(program, '/');
    int app_length = slash != NULL ? (int)(slash - program) + 1 : 0;
    if (app_length > 1 && strncasecmp(path, program, app_length) == 0)
        name = path + app_length;
    else if (strncasecmp(path, own, sizeof(own) - 1) == 0)
        name = path + sizeof(own) - 1;
    if (name == NULL || name[0] == '\0' || name[0] == '.' || strchr(name, '/') != NULL)
        return false;
    return strcasecmp(name, "accept.txt") != 0;
}

/* Where an op may write: inside the pack's folder but never in the player's own files there, and the pack's XML; an op
   that says it is the launcher's: one of the launcher's own files */
static bool target_allowed(const struct rrc_install_op *op)
{
    static const char root[] = "/" RRC_RETRO_REWIND_BASE_DIR "/";
#ifdef RRC_PACK_INSTALL_KEEP
    static const char keep[] = "/" RRC_RETRO_REWIND_BASE_DIR "/" RRC_PACK_INSTALL_KEEP "/";
#endif
    const char *t = op->target;
    int length = strnlen(t, sizeof(op->target));
    if (length < 2 || length >= (int)sizeof(op->target) || t[0] != '/' || t[length - 1] == '/')
        return false;
    for (int i = 0; i < length; i++)
    {
        unsigned char c = (unsigned char)t[i];
        if (c < 0x20 || c > 0x7E || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|')
            return false;
        if (c == '/' && (t[i + 1] == '/' || t[i + 1] == '.'))
            return false; /* no empty parts, no ".", "..", no hidden names */
    }
    if (op->flags & RRC_INSTALL_OP_LAUNCHER)
        return is_launcher_file(t);
    if (strcasecmp(t, RRC_RIIVO_XML_PATH) == 0)
        return true;
    if (strncasecmp(t, root, sizeof(root) - 1) != 0)
        return false;
#ifdef RRC_PACK_INSTALL_KEEP
    if (strncasecmp(t, keep, sizeof(keep) - 1) == 0)
        return false;
#endif
    return true;
}

/* Reads the list and checks it against its own hash. NULL: there is none, or it makes no sense (then *is_there says which). */
static u8 *read_list(bool *is_there)
{
    *is_there = false;
    FILE *file = fopen(UPD "/" RRC_INSTALL_FILE, "rb");
    if (file == NULL)
        return NULL;
    *is_there = true;

    struct rrc_install_header head;
    u8 *all = NULL;
    if (fread(&head, 1, sizeof(head), file) == sizeof(head) && head.magic == RRC_INSTALL_MAGIC && head.version == RRC_INSTALL_VERSION &&
        head.source_count <= RRC_INSTALL_MAX_SOURCES && head.op_count != 0 && head.op_count <= RRC_INSTALL_MAX_OPS &&
        head.total_size == sizeof(head) + head.source_count * sizeof(struct rrc_install_source) + head.op_count * sizeof(struct rrc_install_op))
    {
        all = malloc(head.total_size);
        if (all != NULL)
        {
            memcpy(all, &head, sizeof(head));
            u32 rest = head.total_size - sizeof(head);
            if (fread(all + sizeof(head), 1, rest, file) != rest)
            {
                free(all);
                all = NULL;
            }
        }
    }
    fclose(file);
    if (all == NULL)
        return NULL;

    struct rrc_sha256 sha;
    u8 digest[RRC_SHA256_SIZE];
    rrc_sha256_init(&sha);
    rrc_sha256_update(&sha, all + offsetof(struct rrc_install_header, number), head.total_size - offsetof(struct rrc_install_header, number));
    rrc_sha256_final(&sha, digest);
    if (memcmp(digest, head.hash, RRC_SHA256_SIZE) != 0)
    {
        free(all);
        return NULL;
    }
    ((struct rrc_install_header *)all)->name[sizeof(head.name) - 1] = '\0';
    return all;
}

/* Whether the list's ops are ones this launcher carries out */
static bool check_ops(const struct install *in)
{
    for (int i = 0; i < in->head->source_count; i++)
    {
        if (!is_plain_name(in->sources[i].name))
            return false;
    }
    for (int i = 0; i < in->head->op_count; i++)
    {
        const struct rrc_install_op *op = &in->ops[i];
        if (!target_allowed(op))
            return false;
        if (op->flags & RRC_INSTALL_OP_DELETE)
            continue;
        if (op->source >= in->head->source_count)
            return false;
        const struct rrc_install_source *source = &in->sources[op->source];
        if (op->offset > source->size || op->size > source->size - op->offset)
            return false;
        if ((op->flags & RRC_INSTALL_OP_WHOLE) && (op->offset != 0 || op->size != source->size))
            return false;
    }
    /* a file that is moved can only go to one place, and no two ops may write the same file */
    for (int i = 0; i < in->head->op_count; i++)
    {
        for (int j = i + 1; j < in->head->op_count; j++)
        {
            if (strcasecmp(in->ops[i].target, in->ops[j].target) == 0)
                return false;
            if ((in->ops[i].flags & RRC_INSTALL_OP_WHOLE) && !(in->ops[j].flags & RRC_INSTALL_OP_DELETE) && in->ops[i].source == in->ops[j].source)
                return false;
            if ((in->ops[j].flags & RRC_INSTALL_OP_WHOLE) && !(in->ops[i].flags & RRC_INSTALL_OP_DELETE) && in->ops[i].source == in->ops[j].source)
                return false;
        }
    }
    return true;
}

static void write_result(const struct install *in, u32 result)
{
    struct rrc_install_result_note note;
    memset(&note, 0, sizeof(note));
    note.magic = RRC_INSTALL_RESULT_MAGIC;
    note.result = result;
    note.number = in->head->number;
    note.base = in->head->base;
    memcpy(note.name, in->head->name, sizeof(note.name));
    FILE *file = fopen(UPD "/" RRC_INSTALL_RESULT_FILE, "wb");
    if (file == NULL)
        return;
    fwrite(&note, 1, sizeof(note), file);
    fclose(file);
}

/* ---------------- an install's end, either way ---------------- */

/* The list goes first: without it nothing below is ever looked at as part of an install again */
static void end_install(struct install *in, bool remove_sources)
{
    remove(UPD "/" RRC_INSTALL_FILE);
    marker_remove(RRC_INSTALL_COMMIT_FILE);
    marker_remove(RRC_INSTALL_TRIAL_FILE);
    marker_remove(RRC_INSTALL_UNDO_FILE);
    marker_remove(RRC_INSTALL_GOOD_FILE);
    for (int i = 1; i <= RRC_INSTALL_MAX_STARTS_TITLE; i++)
    {
        char name[16];
        snprintf(name, sizeof(name), RRC_INSTALL_START_FILE, i);
        marker_remove(name);
    }
    clear_folder(RRC_INSTALL_NEW_DIR);
    clear_folder(RRC_INSTALL_OLD_DIR);
    if (remove_sources && in != NULL)
    {
        for (int i = 0; i < in->head->source_count; i++)
        {
            char path[PATH_MAX_LENGTH];
            upd_path(path, in->sources[i].name);
            remove(path);
        }
    }
}

/* What an install that ended without its list may have left behind */
static void remove_leftovers(void)
{
    if (!marker_exists(RRC_INSTALL_COMMIT_FILE) && !marker_exists(RRC_INSTALL_TRIAL_FILE) && !marker_exists(RRC_INSTALL_UNDO_FILE) &&
        !marker_exists(RRC_INSTALL_NEW_DIR) && !marker_exists(RRC_INSTALL_OLD_DIR) && !marker_exists(RRC_INSTALL_GOOD_FILE))
        return;
    end_install(NULL, false);
}

/* ---------------- step 1: everything complete, nothing touched ---------------- */

static bool check_sources(struct install *in)
{
    set_action(in, "checking the downloaded files");
    bool ok = true;
    for (int i = 0; i < in->head->source_count; i++)
    {
        const struct rrc_install_source *source = &in->sources[i];
        char path[PATH_MAX_LENGTH];
        u8 digest[RRC_SHA256_SIZE];
        u32 size;
        upd_path(path, source->name);
        if (!get_file_size(path, &size) || size != source->size || !hash_part(in, path, 0, size, digest, true) || !name_fits(source->name, digest))
        {
            /* (it goes, so that the game can't take it for a file it has already downloaded) */
            remove(path);
            ok = false;
        }
    }
    return ok;
}

/* The files that are a part of a stored one, each written to New/ and read back */
static bool take_out_parts(struct install *in)
{
    /* Both folders new: a file left in one of them from another time would be taken for this install's */
    char folder[PATH_MAX_LENGTH];
    if (!clear_folder(RRC_INSTALL_NEW_DIR) || !clear_folder(RRC_INSTALL_OLD_DIR))
        return false;
    upd_path(folder, RRC_INSTALL_NEW_DIR);
    mkdir(folder, 0777);

    set_action(in, "getting the files ready");
    for (int i = 0; i < in->head->op_count; i++)
    {
        const struct rrc_install_op *op = &in->ops[i];
        if (op->flags & (RRC_INSTALL_OP_DELETE | RRC_INSTALL_OP_WHOLE))
            continue;

        char from[PATH_MAX_LENGTH], to[PATH_MAX_LENGTH];
        upd_path(from, in->sources[op->source].name);
        op_path(to, RRC_INSTALL_NEW_DIR, i, "");

        FILE *src = fopen(from, "rb");
        if (src == NULL)
            return false;
        FILE *dst = fopen(to, "wb");
        if (dst == NULL)
        {
            fclose(src);
            return false;
        }
        bool ok = fseek(src, op->offset, SEEK_SET) == 0;
        struct rrc_sha256 sha;
        u8 written[RRC_SHA256_SIZE], there[RRC_SHA256_SIZE];
        rrc_sha256_init(&sha);
        u32 left = op->size;
        while (ok && left != 0)
        {
            u32 n = left < COPY_BUFFER ? left : COPY_BUFFER;
            if (fread(in->buffer, 1, n, src) != n || fwrite(in->buffer, 1, n, dst) != n)
                ok = false;
            else
            {
                rrc_sha256_update(&sha, in->buffer, n);
                left -= n;
                add_work(in, n);
            }
        }
        fclose(src);
        if (fclose(dst) != 0)
            ok = false;
        rrc_sha256_final(&sha, written);

        u32 size;
        if (!ok || !get_file_size(to, &size) || size != op->size || !hash_part(in, to, 0, size, there, true) || memcmp(written, there, RRC_SHA256_SIZE) != 0)
            return false;
        test_step("part taken out");
    }
    return true;
}

/* ---------------- step 2: into place ---------------- */

/* A move is a rename and nothing else: it copies no data, and what a cut can leave behind is known (below). */
static bool move_file(const char *from, const char *to)
{
#ifdef RRC_TEST_INSTALL
    test_read();
    test_moves++;
    rrc_test_print("INSTALL MOVE %d: %s -> %s\n", test_moves, from, to);
    if (test_cut_move != 0 && test_moves == test_cut_move)
    {
        /* as after a cut between the rename's two writes: the new name is there, the old one still is too */
        FILE *src = fopen(from, "rb");
        FILE *dst = src != NULL ? fopen(to, "wb") : NULL;
        static u8 piece[0x4000];
        size_t n;
        while (dst != NULL && (n = fread(piece, 1, sizeof(piece), src)) > 0)
            fwrite(piece, 1, n, dst);
        if (src != NULL)
            fclose(src);
        if (dst != NULL)
            fclose(dst);
        rrc_test_print("INSTALL: stopped by the test in the middle of move %d (%s -> %s)\n", test_moves, from, to);
        exit(0);
    }
#endif
    if (rename(from, to) != 0)
        return false;
    if (current != NULL)
        current->moves++;
    return true;
}

/*
    Two names, one file.

    FAT renames in two writes: the new name first, then the old one goes. A cut between the two leaves both names on the
    card, pointing at the same clusters. Deleting either one frees the clusters under the other, and whatever is written
    to the card next then lands inside a file that still seems to be there. Nothing here can see clusters, so the rule is:
    where two names that a cut move of this op could have left are both there with the same content, neither is deleted
    by itself. The content is first copied to new files (fresh clusters), one for each name that is to stay; then the
    names go, one right after the other, with nothing written in between; then each copy is copied to its name.
    Only copies from there on: no rename whose cut would do the same again. Old/<n>.del says that the copies are complete
    and the names are going, so a cut in there is finished before anything else is written to the card.

    The names of op n: its target; its source (the stored file, or New/<n>); Old/<n>, the file that was at the target.
    The moves: target -> Old/<n>, source -> target, and when undoing Old/<n> -> target. So the target can be one file
    with Old/<n> or with the source, never those two with each other.
*/
static void twin_paths(int i, char *copy_of_source, char *copy_of_old, char *deleting)
{
    op_path(copy_of_source, RRC_INSTALL_OLD_DIR, i, ".fs");
    op_path(copy_of_old, RRC_INSTALL_OLD_DIR, i, ".fo");
    op_path(deleting, RRC_INSTALL_OLD_DIR, i, ".del");
}

static void source_path(const struct install *in, int i, char *out)
{
    const struct rrc_install_op *op = &in->ops[i];
    out[0] = '\0';
    if (op->flags & RRC_INSTALL_OP_DELETE)
        return;
    if (op->flags & RRC_INSTALL_OP_WHOLE)
        upd_path(out, in->sources[op->source].name);
    else
        op_path(out, RRC_INSTALL_NEW_DIR, i, "");
}

/* With Old/<n>.del there: the names go, then the copies take their places. Can be run again from the top. */
static bool finish_untwin(struct install *in, int i)
{
    const struct rrc_install_op *op = &in->ops[i];
    char src[PATH_MAX_LENGTH], old[PATH_MAX_LENGTH], copy_of_source[PATH_MAX_LENGTH], copy_of_old[PATH_MAX_LENGTH], deleting[PATH_MAX_LENGTH];
    source_path(in, i, src);
    op_path(old, RRC_INSTALL_OLD_DIR, i, "");
    twin_paths(i, copy_of_source, copy_of_old, deleting);

    bool has_source_copy = src[0] != '\0' && path_exists(copy_of_source);
    bool has_old_copy = path_exists(copy_of_old);
    remove(op->target);
    if (has_source_copy)
        remove(src);
    if (has_old_copy)
        remove(old);
    if (path_exists(op->target) || (has_source_copy && path_exists(src)) || (has_old_copy && path_exists(old)))
        return false;
    in->moves++;

    if (has_source_copy)
    {
        if (!copy_file(in, copy_of_source, src))
            return false;
        remove(copy_of_source);
    }
    if (has_old_copy)
    {
        if (!copy_file(in, copy_of_old, old))
            return false;
        remove(copy_of_old);
    }
    remove(deleting);
    if (path_exists(deleting))
        return false;
    test_step("two names of one file: each a file of its own again");
    return true;
}

/*
    The target is there together with a name it may be one file with. 1: it was (same content): the target is gone, and
    the names it shared its content with are files of their own. 0: other content, nothing done. -1: the card fails.
*/
static int untwin(struct install *in, int i, bool with_source, bool with_old)
{
    const struct rrc_install_op *op = &in->ops[i];
    char src[PATH_MAX_LENGTH], old[PATH_MAX_LENGTH], copy_of_source[PATH_MAX_LENGTH], copy_of_old[PATH_MAX_LENGTH], deleting[PATH_MAX_LENGTH];
    source_path(in, i, src);
    op_path(old, RRC_INSTALL_OLD_DIR, i, "");
    twin_paths(i, copy_of_source, copy_of_old, deleting);

    int same_as_source = with_source && src[0] != '\0' ? same_content(in, op->target, src) : 0;
    int same_as_old = with_old ? same_content(in, op->target, old) : 0;
    if (same_as_source < 0 || same_as_old < 0)
        return -1;
    if (same_as_source == 0 && same_as_old == 0)
        return 0;

    remove(copy_of_source);
    remove(copy_of_old);
    bool ok = true;
    if (same_as_source == 1 && !copy_file(in, op->target, copy_of_source))
        ok = false;
    if (ok && same_as_old == 1 && !copy_file(in, op->target, copy_of_old))
        ok = false;
    if (ok && !make_empty_file(deleting))
        ok = false;
    if (!ok)
    {
        remove(copy_of_source);
        remove(copy_of_old);
        return -1;
    }
    test_step("two names of one file: copies made");
    return finish_untwin(in, i) ? 1 : -1;
}

/* Before anything else is written to the card: an op whose names were going when the launcher last ran */
static bool finish_untwins(struct install *in)
{
    char folder[PATH_MAX_LENGTH];
    upd_path(folder, RRC_INSTALL_OLD_DIR);
    DIR *dir = opendir(folder);
    if (dir == NULL)
        return true;
    int pending[4];
    int count = 0;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL)
    {
        unsigned int index;
        if (strlen(entry->d_name) == 8 && strcasecmp(entry->d_name + 4, ".del") == 0 && sscanf(entry->d_name, "%4x", &index) == 1 &&
            index < in->head->op_count && count < 4)
            pending[count++] = (int)index;
    }
    closedir(dir);
    for (int n = 0; n < count; n++)
    {
        if (!finish_untwin(in, pending[n]))
            return false;
    }
    return true;
}

/* One op, looking at what is there: it can be called again after a cut at any point */
static bool commit_op(struct install *in, int i)
{
    const struct rrc_install_op *op = &in->ops[i];
    char old[PATH_MAX_LENGTH], none[PATH_MAX_LENGTH], src[PATH_MAX_LENGTH];
    op_path(old, RRC_INSTALL_OLD_DIR, i, "");
    op_path(none, RRC_INSTALL_OLD_DIR, i, ".new");
    source_path(in, i, src);

    if (op->flags & RRC_INSTALL_OP_DELETE)
    {
        if (!path_exists(op->target))
            return true;
        if (path_exists(old))
            return untwin(in, i, false, true) >= 0; /* (the move was cut; a file that is another one stays) */
        if (!move_file(op->target, old))
            return false;
        test_step("old file moved away (a removed one)");
        return true;
    }

    if (!path_exists(src))
        return path_exists(op->target); /* it is in place already */

    bool has_old = path_exists(old), has_none = path_exists(none);
    if (path_exists(op->target) && (has_old || has_none))
    {
        /* The old file was dealt with and the new one is still to come, and yet there is a file: a move that was cut.
           One that is neither the old nor the new file is nobody's to remove here. */
        if (untwin(in, i, true, has_old) != 1)
            return false;
    }

    if (path_exists(op->target))
    {
        if (!move_file(op->target, old))
            return false;
        test_step("old file moved away");
    }
    else if (!has_old && !has_none)
    {
        make_parents(op->target);
        if (!make_empty_file(none))
            return false;
        test_step("noted: no old file");
    }

    if (!move_file(src, op->target))
        return false;
    test_step("new file in place");
    return true;
}

/*
    The order of a pass: the pack's files as the list has them, then the launcher's own, and of those its program last.
    Until that one is in place, a start after a cut is the old program's, which goes on from here; after it, the new
    one's, which finds the rest done. (The program that runs is in memory: its file can be replaced under it. But what
    it loads later, its runtime-ext and its loader, has to be its own version's: after a pass that moved any of the
    launcher's files, the launcher starts its program from the card anew, see rrc_pack_install_pending.)

    What this can't cover: between the two renames that replace the program (the old one away, the new one into place)
    the card has no program, and nothing starts by itself after a cut right there. Whichever version of the program
    somebody then puts there by hand goes on from the markers: the op takes a file that is the old one or the new one
    for what it is, and one that is neither makes the pass fail, which undoes it.
*/
static int op_stage(const struct install *in, int i)
{
    const struct rrc_install_op *op = &in->ops[i];
    if (!(op->flags & RRC_INSTALL_OP_LAUNCHER))
        return 0;
    return is_launcher_program(op->target) ? 2 : 1;
}

static bool commit(struct install *in)
{
    char folder[PATH_MAX_LENGTH];
    upd_path(folder, RRC_INSTALL_OLD_DIR);
    mkdir(folder, 0777);

    /* (a second line, in the console's next row: a cut is finished at the next start, but nobody should try it) */
    set_action(in, "installing\n  Please don't turn the console off.");
    for (int stage = 0; stage < 3; stage++)
    {
        for (int i = 0; i < in->head->op_count; i++)
        {
            if (op_stage(in, i) != stage)
                continue;
            int moves_before = in->moves;
            if (!commit_op(in, i))
                return false;
            if (stage != 0 && in->moves != moves_before)
                in->launcher_changed = true;
            add_work(in, 0x8000);
        }
    }

    /* Updates that ran on top of the pack belong to the beta it was: no loader may ever take them for this one */
    static const char regions[] = "PEJK";
    for (int r = 0; r < 4; r++)
    {
        char name[16];
        snprintf(name, sizeof(name), "State%c.pul", regions[r]);
        marker_remove(name);
        snprintf(name, sizeof(name), "Try%c.pul", regions[r]);
        marker_remove(name);
    }
    return true;
}

/* ---------------- undoing ---------------- */

/* The target as it was before the op, from whatever state the op is in. Can be called again after a cut at any point. */
static bool undo_op(struct install *in, int i)
{
    const struct rrc_install_op *op = &in->ops[i];
    char old[PATH_MAX_LENGTH], none[PATH_MAX_LENGTH], src[PATH_MAX_LENGTH];
    op_path(old, RRC_INSTALL_OLD_DIR, i, "");
    op_path(none, RRC_INSTALL_OLD_DIR, i, ".new");
    source_path(in, i, src);
    bool has_source = src[0] != '\0' && path_exists(src);

    if (path_exists(old))
    {
        if (path_exists(op->target))
        {
            /* the new file; or the old one already, under both names (a move that was cut, either way round) */
            int twin = untwin(in, i, has_source, true);
            if (twin < 0)
                return false;
            if (twin == 0)
            {
                remove(op->target);
                if (path_exists(op->target))
                    return false;
                in->moves++;
            }
            test_step("new file removed");
        }
        if (!move_file(old, op->target))
            return false;
        test_step("old file back");
    }
    else if (path_exists(none))
    {
        if (path_exists(op->target))
        {
            int twin = has_source ? untwin(in, i, true, false) : 0;
            if (twin < 0)
                return false;
            if (twin == 0)
            {
                remove(op->target);
                if (path_exists(op->target))
                    return false;
                in->moves++;
            }
        }
        remove(none);
        if (path_exists(none))
            return false;
        test_step("new file removed (there was none before)");
    }
    return true;
}

static bool undo(struct install *in)
{
    set_action(in, "putting the old files back\n  Please don't turn the console off.");
    for (int stage = 2; stage >= 0; stage--)
    {
        for (int i = in->head->op_count - 1; i >= 0; i--)
        {
            if (op_stage(in, i) != stage)
                continue;
            int moves_before = in->moves;
            if (!undo_op(in, i))
                return false;
            if (stage != 0 && in->moves != moves_before)
                in->launcher_changed = true;
            add_work(in, 0x8000);
        }
    }
    return true;
}

/* ---------------- the whole of it ---------------- */

static int read_good_level(const struct install *in)
{
    struct rrc_install_good good;
    FILE *file = fopen(UPD "/" RRC_INSTALL_GOOD_FILE, "rb");
    if (file == NULL)
        return 0;
    int level = 0;
    if (fread(&good, 1, sizeof(good), file) == sizeof(good) && good.magic == RRC_INSTALL_GOOD_MAGIC && good.number == in->head->number)
        level = (int)good.level;
    fclose(file);
    return level;
}

static int count_starts(void)
{
    int count = 0;
    for (int i = 1; i <= RRC_INSTALL_MAX_STARTS_TITLE; i++)
    {
        char name[16];
        snprintf(name, sizeof(name), RRC_INSTALL_START_FILE, i);
        if (marker_exists(name))
            count = i;
    }
    return count;
}

static void total_work(struct install *in, bool with_checks)
{
    u64 total = (u64)in->head->op_count * 0x8000;
    if (with_checks)
    {
        for (int i = 0; i < in->head->source_count; i++)
            total += in->sources[i].size;
        for (int i = 0; i < in->head->op_count; i++)
        {
            if (!(in->ops[i].flags & (RRC_INSTALL_OP_DELETE | RRC_INSTALL_OP_WHOLE)))
                total += (u64)in->ops[i].size * 2;
        }
    }
    in->work_total = total;
    in->work_done = 0;
    in->shown_percent = -1;
}

enum rrc_install_outcome rrc_pack_install_pending(void *xfb, bool is_again)
{
    bool is_there;
    u8 *all = read_list(&is_there);
    if (all == NULL)
    {
        if (is_there)
        {
            /* A list that can't be read. If its files were already going into the pack, there is no way to know how far that
               got: the player has to be told. Otherwise it is simply not used. */
            bool was_started = marker_exists(RRC_INSTALL_COMMIT_FILE) || marker_exists(RRC_INSTALL_TRIAL_FILE) || marker_exists(RRC_INSTALL_UNDO_FILE);
            if (was_started)
            {
#ifdef RRC_TEST_INSTALL
                rrc_test_print("INSTALL TELLS: the list of an install that had begun can no longer be read\n");
#else
                char *lines[] = {"An update was being installed, and its list",
                                 "on the SD card can no longer be read.",
                                 "",
                                 "If the game does not start, put the pack's",
                                 "zip on the card again."};
                rrc_prompt_1_option(xfb, lines, 5, "OK");
                rrc_con_clear(true);
#endif
            }
            end_install(NULL, false);
        }
        else
            remove_leftovers();
        return RRC_INSTALL_NOTHING;
    }

    struct install in;
    memset(&in, 0, sizeof(in));
    in.head = (struct rrc_install_header *)all;
    in.sources = (struct rrc_install_source *)(all + sizeof(struct rrc_install_header));
    in.ops = (struct rrc_install_op *)(all + sizeof(struct rrc_install_header) + in.head->source_count * sizeof(struct rrc_install_source));
    in.xfb = xfb;
    in.buffer = malloc(COPY_BUFFER);
    current = &in;
    bool changed = false;

    bool is_undoing = marker_exists(RRC_INSTALL_UNDO_FILE);
    bool is_trial = marker_exists(RRC_INSTALL_TRIAL_FILE);
    bool is_committing = marker_exists(RRC_INSTALL_COMMIT_FILE);

    if (in.buffer == NULL || !check_ops(&in))
    {
        /* (nothing this launcher can carry out; if it was begun by another version of it, that one has to finish it) */
        if (!is_undoing && !is_trial && !is_committing)
            end_install(NULL, false);
        goto done;
    }

    /* Names that were going when the launcher last ran go first: nothing else is written to the card before that */
    if ((is_undoing || is_trial || is_committing) && !finish_untwins(&in))
        stuck(&in);

    if (!is_undoing && !is_trial && !is_committing)
    {
        /* As the game left it. Is it for the pack that is there? */
        char pack_name[24];
        if ((u32)rrc_pack_read_version(pack_name, sizeof(pack_name)) != in.head->base)
        {
            end_install(NULL, false);
            goto done;
        }

        total_work(&in, true);
        if (!check_sources(&in))
        {
            write_result(&in, RRC_INSTALL_RESULT_DAMAGED);
            end_install(NULL, false);
            tell(&in, "The downloaded update was damaged on the SD card.", "Nothing was changed.", "The game will download it again.");
            goto done;
        }

        u64 needed = 0x100000;
        for (int i = 0; i < in.head->op_count; i++)
        {
            if (!(in.ops[i].flags & (RRC_INSTALL_OP_DELETE | RRC_INSTALL_OP_WHOLE)))
                needed += in.ops[i].size + 0x8000;
        }
        unsigned long long free_bytes = 0;
        struct rrc_result free_res = rrc_sd_get_free_space(&free_bytes);
        bool has_room = rrc_result_is_error(free_res) || free_bytes >= needed;
        rrc_result_free(free_res);

        if (!has_room || !take_out_parts(&in) || !marker_make(RRC_INSTALL_COMMIT_FILE))
        {
            write_result(&in, RRC_INSTALL_RESULT_CARD);
            end_install(NULL, false);
            tell(&in, has_room ? "The update could not be written to the SD card." : "The SD card is too full to install the update.", "Nothing was changed.",
                 has_room ? "Check that the card is not write-protected." : "Free some space, then download it again.");
            goto done;
        }
        test_step("commit marked");
        is_committing = true;
    }
    else
        total_work(&in, false);

    if (is_committing && !is_trial && !is_undoing)
    {
        changed = true;
        if (commit(&in) && marker_make(RRC_INSTALL_TRIAL_FILE))
        {
            test_step("trial marked");
            marker_remove(RRC_INSTALL_COMMIT_FILE);
            remove_folder(RRC_INSTALL_NEW_DIR);
            set_action(&in, "installed");
            goto done;
        }
        /* A step that the card refused: back to what was there */
        if (!marker_make(RRC_INSTALL_UNDO_FILE) || !undo(&in))
            stuck(&in);
        write_result(&in, RRC_INSTALL_RESULT_CARD);
        end_install(NULL, false);
        tell(&in, "The update could not be installed on the SD card.", "The pack is as it was before.", "");
        goto done;
    }

    if (is_undoing)
    {
        /* An undo that was cut. Why it began: Commit.pul is still there if the install itself failed, and gone (Trial.pul
           took its place) if the installed beta didn't start */
        bool from_commit = is_committing && !is_trial;
        changed = true;
        if (!undo(&in))
            stuck(&in);
        write_result(&in, from_commit ? RRC_INSTALL_RESULT_CARD : RRC_INSTALL_RESULT_NOSTART);
        end_install(NULL, false);
        if (from_commit)
            tell(&in, "The update could not be installed on the SD card.", "The pack is as it was before.", "");
        else
        {
            char line[64];
            snprintf(line, sizeof(line), "%s did not start on this console.", in.head->name);
            tell(&in, line, "The pack is the beta it was before again.", "");
        }
        goto done;
    }

    /* Installed, and waiting for the game to say that it starts */
    {
        if (is_committing)
            marker_remove(RRC_INSTALL_COMMIT_FILE); /* (cut between the two markers) */
        int level = read_good_level(&in);
        if (level >= RRC_INSTALL_GOOD_MENU)
        {
            end_install(&in, true);
            goto done;
        }
        if (is_again)
            goto done; /* (this program started anew after it replaced its own files: the same start of the game as before) */
        int starts = count_starts();
        int limit = level >= RRC_INSTALL_GOOD_TITLE ? RRC_INSTALL_MAX_STARTS_TITLE : RRC_INSTALL_MAX_STARTS;
        if (starts + 1 >= limit)
        {
            changed = true;
            if (!marker_make(RRC_INSTALL_UNDO_FILE) || !undo(&in))
                stuck(&in);
            write_result(&in, RRC_INSTALL_RESULT_NOSTART);
            end_install(NULL, false);
            char line[64];
            snprintf(line, sizeof(line), "%s did not start on this console.", in.head->name);
            tell(&in, line, "The pack is the beta it was before again.", "");
            goto done;
        }
        snprintf(start_marker, sizeof(start_marker), RRC_INSTALL_START_FILE, starts + 1);
        marker_make(start_marker);
    }

done:
    current = NULL;
    free(in.buffer);
    free(all);
    return in.launcher_changed ? RRC_INSTALL_LAUNCHER : changed ? RRC_INSTALL_CHANGED : RRC_INSTALL_NOTHING;
}

void rrc_pack_install_menu(bool is_waiting)
{
#ifdef RRC_TEST_INSTALL
    rrc_test_print("MENU: %s%s%s\n", is_waiting ? "up, waiting for the player" : "the player starts the game", start_marker[0] != '\0' ? ", " : "", start_marker);
#endif
    if (start_marker[0] == '\0')
        return;
    if (is_waiting)
        marker_remove(start_marker);
    else
        marker_make(start_marker);
}

#endif
