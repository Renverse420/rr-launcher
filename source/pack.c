/*
    pack.c - helpers of the pack mode (a Pulsar pack other than Retro Rewind, see packs/)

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

#include "pack.h"
#include "console.h"

#ifdef RRC_PACK_PULSAR

#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <packblock.h>

int rrc_pack_read_version(char *name, int name_size)
{
    if (name_size > 0)
        name[0] = '\0';

    FILE *file = fopen(RRC_PACK_VERSION_FILE, "r");
    if (!file)
        return 0;

    char text[64];
    int read = fread(text, 1, sizeof(text) - 1, file);
    fclose(file);
    if (read <= 0)
        return 0;
    text[read] = '\0';

    int number = 0;
    int i = 0;
    while (i < 6 && text[i] >= '0' && text[i] <= '9')
    {
        number = number * 10 + (text[i] - '0');
        i++;
    }

    // the second line
    while (text[i] != '\0' && text[i] != '\n')
        i++;
    if (text[i] == '\n')
        i++;
    int out = 0;
    while (text[i] != '\0' && text[i] != '\r' && text[i] != '\n' && out < name_size - 1)
        name[out++] = text[i++];
    if (name_size > 0)
        name[out] = '\0';
    if (out == 0 && number > 0)
        snprintf(name, name_size, RRC_PACK_BETA_NAME " %d", number);

    return number;
}

bool rrc_pack_is_restart = false;

bool rrc_pack_restart_requested(int argc, char **argv)
{
    bool by_game = false;
    for (int i = 1; i < argc; i++)
    {
        if (argv[i] != NULL && strcmp(argv[i], RRC_PACK_RESTART_ARGUMENT) == 0)
            by_game = true;
    }

    bool noted = false;
    bool promises_argument = false;
    FILE *note = fopen(RRC_PACK_RESTART_NOTE, "r");
    if (note)
    {
        noted = true;
        promises_argument = fgetc(note) != EOF;
        fclose(note);
        remove(RRC_PACK_RESTART_NOTE);
    }

    // An empty note is an older game's, which has no other way to say it. One with something in it without the
    // argument was left by a restart that never got here.
    rrc_pack_is_restart = by_game || (noted && !promises_argument);
#ifdef RRC_PACK_RESTART_ATTEMPT
    if (by_game)
        remove(RRC_PACK_RESTART_ATTEMPT);
#endif
#ifdef RRC_TEST_INSTALL
    rrc_test_print("RESTART: note %d, with content %d, argument %d of %d: %s\n", noted, promises_argument, by_game, argc,
           rrc_pack_is_restart ? "the game's own start" : (noted ? "a note left over" : "a start by hand"));
#endif
    return rrc_pack_is_restart;
}

void rrc_pack_resolve_path(const char *in, char *out, int out_size)
{
    // The disc's id, copied there when the disc was found (disc_loader.c): "RMCP01"
    const char *disc = (const char *)0x80000000;
    static const struct
    {
        const char *name;
        int from;
        int length;
    } variables[] = {{"{$__gameid}", 0, 3}, {"{$__region}", 3, 1}, {"{$__maker}", 4, 2}};

    int o = 0;
    while (*in != '\0' && o < out_size - 1)
    {
        bool replaced = false;
        for (int v = 0; v < 3; v++)
        {
            int name_length = strlen(variables[v].name);
            if (strncmp(in, variables[v].name, name_length) != 0)
                continue;
            for (int i = 0; i < variables[v].length && o < out_size - 1; i++)
                out[o++] = disc[variables[v].from + i];
            in += name_length;
            replaced = true;
            break;
        }
        if (!replaced)
            out[o++] = *in++;
    }
    out[o] = '\0';
}

static bool is_element(mxml_node_t *node, const char *name)
{
    return node != NULL && mxmlGetType(node) == MXML_ELEMENT && strcmp(mxmlGetElement(node), name) == 0;
}

mxml_node_t *rrc_pack_wiidisc(mxml_node_t *top)
{
    if (is_element(top, "wiidisc"))
        return top;
    return mxmlFindElement(top, top, "wiidisc", NULL, NULL, MXML_DESCEND);
}

/* The next <choice> from `node' on, among its siblings. */
static mxml_node_t *next_choice(mxml_node_t *node)
{
    while (node != NULL && !is_element(node, "choice"))
        node = mxmlGetNextSibling(node);
    return node;
}

static mxml_node_t *first_choice(mxml_node_t *top)
{
    mxml_node_t *option = mxmlFindElement(top, top, "option", "name", RRC_PACK_OPTION, MXML_DESCEND);
    if (option == NULL)
        return NULL;
    return next_choice(mxmlGetFirstChild(option));
}

int rrc_pack_choice_count(mxml_node_t *top)
{
    int count = 0;
    for (mxml_node_t *choice = first_choice(top); choice != NULL; choice = next_choice(mxmlGetNextSibling(choice)))
        count++;
    return count;
}

mxml_node_t *rrc_pack_choice(mxml_node_t *top, int index)
{
    mxml_node_t *choice = first_choice(top);
    for (int i = 0; i < index && choice != NULL; i++)
        choice = next_choice(mxmlGetNextSibling(choice));
    return choice;
}

bool rrc_pack_choice_save_folder(mxml_node_t *top, mxml_node_t *choice, char *out, int out_size)
{
    mxml_node_t *wiidisc = rrc_pack_wiidisc(top);
    if (wiidisc == NULL || choice == NULL)
        return false;

    // Each <patch id="..."/> of the choice names a <patch id="..."> right below <wiidisc>
    for (mxml_node_t *use = mxmlGetFirstChild(choice); use != NULL; use = mxmlGetNextSibling(use))
    {
        if (!is_element(use, "patch"))
            continue;
        const char *id = mxmlElementGetAttr(use, "id");
        if (id == NULL)
            continue;

        for (mxml_node_t *patch = mxmlGetFirstChild(wiidisc); patch != NULL; patch = mxmlGetNextSibling(patch))
        {
            if (!is_element(patch, "patch"))
                continue;
            const char *patch_id = mxmlElementGetAttr(patch, "id");
            if (patch_id == NULL || strcmp(patch_id, id) != 0)
                continue;

            mxml_node_t *savegame = mxmlFindElement(patch, patch, "savegame", NULL, NULL, MXML_DESCEND_FIRST);
            const char *external = savegame != NULL ? mxmlElementGetAttr(savegame, "external") : NULL;
            if (external != NULL)
            {
                rrc_pack_resolve_path(external, out, out_size);
                return true;
            }
        }
    }
    return false;
}

#endif
