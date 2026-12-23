/*
    pack_settings.c - the settings menu of the pack mode (a Pulsar pack other than Retro Rewind, see packs/)

    Copyright (C) 2025  Retro Rewind Team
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

#ifdef RRC_PACK_PULSAR

/*
    settings.c's menu cut down to what a pack needs: Launch, the save folder, Save changes, Exit.
    The save folder's choices are the pack option's <choice>s in the XML, the same list Riivolution shows.
    It is the first thing the launcher shows once the disc is there, and it waits for the player (main.c).
*/

#include "shutdown.h"
#include "settings.h"
#include "util.h"
#include "console.h"
#include "settingsfile.h"
#include "prompt.h"
#include "pack.h"
#include "pack_install.h"
#include "pad.h"
#include "ui.h"
#include "pack_channel.h"
#include <riivo.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <mxml.h>
#include <gccore.h>

#ifdef RRC_PACK_UI

/*
    The same menu on the drawn screen (ui.c). "Save changes" is gone: the save folder that is chosen when the menu is left is kept.
*/
enum pack_entry
{
    ENTRY_LAUNCH,
    ENTRY_SAVE_FOLDER,
#ifdef RRC_PACK_CHANNEL
    ENTRY_CHANNEL,
#endif
    ENTRY_EXIT,
    ENTRY_COUNT
};

enum rrc_settings_result rrc_settings_display(void *xfb, struct rrc_settingsfile *stored_settings, struct rrc_result *result)
{
    *result = rrc_result_success;

    FILE *xml_file = fopen(RRC_RIIVO_XML_PATH, "r");
    if (!xml_file)
    {
        *result = rrc_result_create_error_errno(errno, "Failed to open " RRC_RIIVO_XML_PATH);
        return RRC_SETTINGS_ERROR;
    }
    mxml_node_t *xml_top = mxmlLoadFile(NULL, xml_file, NULL);
    fclose(xml_file);

    u32 choice_count = xml_top != NULL ? rrc_pack_choice_count(xml_top) : 0;
    if (choice_count == 0)
    {
        if (xml_top != NULL)
            mxmlDelete(xml_top);
        *result = rrc_result_create_error_corrupted_rr_xml("no option \"" RRC_PACK_OPTION "\" with choices in the xml");
        return RRC_SETTINGS_ERROR;
    }
    if (stored_settings->save_choice >= choice_count)
    {
        stored_settings->save_choice = RRC_SETTINGSFILE_SAVE_CHOICE_DEFAULT;
    }
    u32 saved_choice = stored_settings->save_choice;
#ifdef RRC_PACK_CHANNEL
    struct rrc_channel_entry channel;
    rrc_channel_check(&channel);
#endif
#ifdef RRC_PACK_INSTALLS
    rrc_pack_install_menu(true);
#endif

    int selected = ENTRY_LAUNCH;
    enum rrc_settings_result outcome = RRC_SETTINGS_EXIT;
    bool done = false;
    while (!done)
    {
        mxml_node_t *choice = rrc_pack_choice(xml_top, stored_settings->save_choice);
        const char *name = choice != NULL ? mxmlElementGetAttr(choice, "name") : NULL;
        // where that is: Riivolution's list only has the choices' names
        char folder[128];
        char place[160];
        if (rrc_pack_choice_save_folder(xml_top, choice, folder, sizeof(folder)))
            snprintf(place, sizeof(place), "sd:%s", folder);
        else
            snprintf(place, sizeof(place), "The console's own save");
        const struct rrc_ui_entry entries[ENTRY_COUNT] = {
            [ENTRY_LAUNCH] = {"Start " RRC_PACK_NAME, NULL, NULL, "Starts with the save folder below."},
            [ENTRY_SAVE_FOLDER] = {"Save folder", name != NULL ? name : "?", place, "The same choices as in Riivolution."},
#ifdef RRC_PACK_CHANNEL
            [ENTRY_CHANNEL] = {"Wii Menu channel", channel.value, channel.below, "The launcher as a channel on the Wii Menu."},
#endif
            [ENTRY_EXIT] = {"Exit", NULL, NULL, "Leaves the launcher."},
        };
        rrc_ui_menu(entries, ENTRY_COUNT, selected);

        // Wait for a button: nothing on the screen changes until then
        while (1)
        {
            usleep(RRC_WPAD_LOOP_TIMEOUT);
            rrc_shutdown_check();
            struct pad_state pad = rrc_pad_buttons();

            if (rrc_pad_home_pressed(pad))
            {
                done = true;
                break;
            }
            if (rrc_pad_down_pressed(pad))
            {
                selected = selected < ENTRY_COUNT - 1 ? selected + 1 : 0;
                break;
            }
            if (rrc_pad_up_pressed(pad))
            {
                selected = selected > 0 ? selected - 1 : ENTRY_COUNT - 1;
                break;
            }
            if (selected == ENTRY_SAVE_FOLDER && rrc_pad_left_pressed(pad))
            {
                stored_settings->save_choice = stored_settings->save_choice > 0 ? stored_settings->save_choice - 1 : choice_count - 1;
                break;
            }
            if (selected == ENTRY_SAVE_FOLDER && (rrc_pad_right_pressed(pad) || rrc_pad_a_pressed(pad)))
            {
                stored_settings->save_choice = stored_settings->save_choice + 1 < choice_count ? stored_settings->save_choice + 1 : 0;
                break;
            }
#ifdef RRC_PACK_CHANNEL
            if (selected == ENTRY_CHANNEL && rrc_pad_a_pressed(pad))
            {
                rrc_channel_on_press(xfb);
                rrc_channel_check(&channel);
                break;
            }
#endif
            if (rrc_pad_a_pressed(pad))
            {
                outcome = selected == ENTRY_LAUNCH ? RRC_SETTINGS_LAUNCH : RRC_SETTINGS_EXIT;
                done = true;
                break;
            }
        }
    }
    if (stored_settings->save_choice != saved_choice)
    {
        struct rrc_result res = rrc_settingsfile_store(stored_settings);
        rrc_result_error_check_error_normal(res, xfb);
    }

#ifdef RRC_PACK_INSTALLS
    if (outcome == RRC_SETTINGS_LAUNCH)
        rrc_pack_install_menu(false);
#endif
    mxmlDelete(xml_top);
    return outcome;
}

#else

enum pack_entry
{
    ENTRY_LAUNCH,
    ENTRY_SAVE_FOLDER,
    ENTRY_SAVE_CHANGES,
    ENTRY_EXIT,
    ENTRY_COUNT
};

static const char *const labels[ENTRY_COUNT] = {"Launch Game", "Save folder", "Save changes", "Exit"};
/* rows from RRC_SETTINGS_ROW_START: an empty one above each entry but the first, two lines under the save folder for where it is */
static const int rows[ENTRY_COUNT] = {0, 2, 6, 8};
static const char cursor_icon[] = ">> ";
/* The chosen entry is a light bar across its row with dark text; the others plain. (Whole sequences: the console of
   libogc 3 takes the 0 in "37;0m" for "everything back to normal", so the two halves of a colour pair can't be combined.) */
static const char colours_chosen[] = "\x1b[0m\x1b[47m\x1b[30m";
static const char colours_plain[] = "\x1b[0m";

static bool ask_to_save(void *xfb)
{
    char *lines[] = {
        "There are unsaved changes.\n",
        "Would you like to save before exiting settings?"};

    return rrc_prompt_yes_no(xfb, lines, sizeof(lines) / sizeof(char *)) == RRC_PROMPT_RESULT_YES;
}

enum rrc_settings_result rrc_settings_display(void *xfb, struct rrc_settingsfile *stored_settings, struct rrc_result *result)
{
    *result = rrc_result_success;

    FILE *xml_file = fopen(RRC_RIIVO_XML_PATH, "r");
    if (!xml_file)
    {
        *result = rrc_result_create_error_errno(errno, "Failed to open " RRC_RIIVO_XML_PATH);
        return RRC_SETTINGS_ERROR;
    }
    mxml_node_t *xml_top = mxmlLoadFile(NULL, xml_file, NULL);
    fclose(xml_file);

    int choice_count = xml_top != NULL ? rrc_pack_choice_count(xml_top) : 0;
    if (choice_count == 0)
    {
        if (xml_top != NULL)
            mxmlDelete(xml_top);
        *result = rrc_result_create_error_corrupted_rr_xml("no option \"" RRC_PACK_OPTION "\" with choices in the xml");
        return RRC_SETTINGS_ERROR;
    }
    if (stored_settings->save_choice >= choice_count)
    {
        stored_settings->save_choice = RRC_SETTINGSFILE_SAVE_CHOICE_DEFAULT;
    }
    u32 saved_choice = stored_settings->save_choice;

    rrc_con_clear(true);
#ifdef RRC_PACK_INSTALLS
    rrc_pack_install_menu(true);
#endif

    int selected = ENTRY_LAUNCH;
    const char *status_message = "";
    enum rrc_settings_result outcome = RRC_SETTINGS_EXIT;
    bool done = false;

    while (!done)
    {
        rrc_shutdown_check();
        bool has_unsaved_changes = stored_settings->save_choice != saved_choice;

        for (int i = 0; i < ENTRY_COUNT; i++)
        {
            int row = RRC_SETTINGS_ROW_START + rows[i];
            bool is_selected = selected == i;
            // (the row is emptied in the colours it gets: that is the bar)
            printf("%s", is_selected ? colours_chosen : colours_plain);
            rrc_con_clear_line(row);
            rrc_con_cursor_seek_to(row, 0);
            printf("%s%s  ", is_selected ? cursor_icon : "   ", labels[i]);

            if (i == ENTRY_SAVE_FOLDER)
            {
                mxml_node_t *choice = rrc_pack_choice(xml_top, stored_settings->save_choice);
                const char *name = choice != NULL ? mxmlElementGetAttr(choice, "name") : NULL;
                printf("%s%s%s%s", is_selected ? "< " : "", name != NULL ? name : "?", is_selected ? " >" : "", has_unsaved_changes ? " *" : "");
                printf("%s", colours_plain);

                // where that is: Riivolution's list only has the choices' names
                char folder[128];
                bool has_folder = rrc_pack_choice_save_folder(xml_top, choice, folder, sizeof(folder));
                rrc_con_clear_line(row + 1);
                rrc_con_clear_line(row + 2);
                rrc_con_cursor_seek_to(row + 1, strlen(cursor_icon) + 2);
                if (has_folder)
                    printf("sd:%s", folder);
                else
                    printf("(the console's own save)");
            }
            else if (i == ENTRY_SAVE_CHANGES)
            {
                // what came of it, in the row below: in the bar it would cut a hole
                printf("%s", colours_plain);
                rrc_con_clear_line(row + 1);
                rrc_con_cursor_seek_to(row + 1, strlen(cursor_icon) + 2);
                printf("%s", status_message);
            }

            printf("%s", colours_plain);
        }

        rrc_con_cursor_seek_to(rrc_con_get_rows() - 2, strlen(cursor_icon));
        printf("Use the D-Pad to navigate.");

        // Wait for a button: nothing on the screen changes until then
        while (1)
        {
            rrc_shutdown_check();
#ifdef RRC_TEST_MENU
            // A test build, for a picture: an emulator only dumps a frame that differs from the last one. The first pixel's brightness, by one step
            *(u8 *)xfb ^= 1;
#endif
            struct pad_state pad = rrc_pad_buttons();

            if (rrc_pad_home_pressed(pad))
            {
                done = true;
                break;
            }
            if (rrc_pad_down_pressed(pad))
            {
                selected = selected < ENTRY_COUNT - 1 ? selected + 1 : 0;
                break;
            }
            if (rrc_pad_up_pressed(pad))
            {
                selected = selected > 0 ? selected - 1 : ENTRY_COUNT - 1;
                break;
            }
            if (selected == ENTRY_SAVE_FOLDER && rrc_pad_left_pressed(pad))
            {
                stored_settings->save_choice = stored_settings->save_choice > 0 ? stored_settings->save_choice - 1 : choice_count - 1;
                status_message = "";
                break;
            }
            if (selected == ENTRY_SAVE_FOLDER && rrc_pad_right_pressed(pad))
            {
                stored_settings->save_choice = stored_settings->save_choice + 1 < choice_count ? stored_settings->save_choice + 1 : 0;
                status_message = "";
                break;
            }
            if (rrc_pad_a_pressed(pad))
            {
                if (selected == ENTRY_SAVE_CHANGES)
                {
                    struct rrc_result res = rrc_settingsfile_store(stored_settings);
                    if (rrc_result_is_error(res))
                    {
                        status_message = "\x1b[0m\x1b[41m\x1b[37;1mError saving changes.\x1b[0m";
                        rrc_result_error_check_error_normal(res, xfb);
                    }
                    else
                    {
                        saved_choice = stored_settings->save_choice;
                        status_message = "\x1b[0m\x1b[32;1mChanges saved.\x1b[0m";
                    }
                    break;
                }
                if (selected == ENTRY_LAUNCH || selected == ENTRY_EXIT)
                {
                    if (has_unsaved_changes && ask_to_save(xfb))
                    {
                        struct rrc_result res = rrc_settingsfile_store(stored_settings);
                        rrc_result_error_check_error_normal(res, xfb);
                    }
                    outcome = selected == ENTRY_LAUNCH ? RRC_SETTINGS_LAUNCH : RRC_SETTINGS_EXIT;
                    done = true;
                    break;
                }
            }

            usleep(RRC_WPAD_LOOP_TIMEOUT);
        }
        usleep(RRC_WPAD_LOOP_TIMEOUT);
    }

#ifdef RRC_PACK_INSTALLS
    if (outcome == RRC_SETTINGS_LAUNCH)
        rrc_pack_install_menu(false);
#endif
    mxmlDelete(xml_top);
    return outcome;
}

#endif

#endif
