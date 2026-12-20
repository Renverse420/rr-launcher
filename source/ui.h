/*
    ui.h - the drawn screen of the pack mode: menu rows, windows and a bar in place of the text console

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

#ifndef RRC_UI_H
#define RRC_UI_H

/*
    For a pack whose header sets RRC_PACK_UI (packs/classic.h); it can also set the colours (the RRC_UI_... at the top of ui.c).
    Everything lies on the pack's picture (RRC_PACK_BANNER, RRC_PACK_BANNER_WIDE), which is the whole screen here, without a frame
    for a console. The console is still there underneath, for an exception's registers.

    These functions only draw. Who calls them waits for the buttons (prompt.c, pack_settings.c, main.c).
*/
#ifdef RRC_PACK_UI

#include <stdbool.h>

/* The screen to draw on from now on */
void rrc_ui_init(void *xfb);

/* What rrc_con_update says: what the launcher is doing (the texts the console shows, turned into plain words), and how far it is */
void rrc_ui_progress(const char *action, int percent);

/* Before the game starts by itself */
void rrc_ui_countdown(int ms_left, int ms_total);

/* One line in a window, for a moment in which nothing can be pressed */
void rrc_ui_notice(const char *line);

/* A window with text and one or two buttons, the `chosen' one lit. `lines' are the ones the console would show: lines that belong
   together are joined and broken anew, an empty one starts a paragraph, and a first line that stands alone is the title. */
void rrc_ui_window(char *const *lines, int count, const char *const *buttons, int button_count, int chosen);

struct rrc_ui_entry
{
    const char *label;
    const char *value; /* at the right end, between arrows while the entry is chosen; NULL: none */
    const char *below; /* a small line under the entry; NULL: none */
    const char *help;  /* what the line at the bottom says while the entry is chosen */
};

void rrc_ui_menu(const struct rrc_ui_entry *entries, int count, int chosen);

/* The same window with an error, which closes by itself after `seconds'; then the launcher ends */
void rrc_ui_end_with_error(char *const *lines, int count, int seconds) __attribute__((noreturn));

/* In place of RRC_FATAL's printf */
void rrc_ui_fatal(const char *format, ...) __attribute__((noreturn, format(printf, 1, 2)));

#endif

#endif
