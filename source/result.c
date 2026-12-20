/*
    result.c - Error and success handling implementation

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

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <gccore.h>

#include "shutdown.h"
#include "prompt.h"
#include "result.h"
#include "time.h"
#include "console.h"
#include "ui.h"

const struct rrc_result rrc_result_success = {.err = NULL};

static struct rrc_result_error *alloc_error(enum rrc_result_error_source esource, union rrc_result_error_inner einner,
                                            const char *context)
{
    int contextlen = strlen(context);
    struct rrc_result_error *err = malloc(sizeof(struct rrc_result_error) + contextlen + 1);
    err->source = esource;
    err->inner = einner;
    strncpy(err->context, context, contextlen + 1);
    return err;
}

struct rrc_result rrc_result_create_error_curl(CURLcode error, const char *context)
{
    union rrc_result_error_inner einner = {.ccode = error};
    struct rrc_result res = {.err = alloc_error(ESOURCE_CURL, einner, context)};
    return res;
}

struct rrc_result rrc_result_create_error_errno(int eno, const char *context)
{
    union rrc_result_error_inner einner = {.errnocode = eno};
    struct rrc_result res = {.err = alloc_error(ESOURCE_ERRNO, einner, context)};
    return res;
}

struct rrc_result rrc_result_create_error_sdcard(int eno, const char *context)
{
    union rrc_result_error_inner einner = {.errnocode = eno};
    struct rrc_result res = {.err = alloc_error(ESOURCE_SD_CARD, einner, context)};
    return res;
}

struct rrc_result rrc_result_create_error_zip(int error, const char *context)
{
    union rrc_result_error_inner einner = {.ziperr = error};
    struct rrc_result res = {.err = alloc_error(ESOURCE_ZIP, einner, context)};
    return res;
}

struct rrc_result rrc_result_create_error_corrupted_settingsfile(const char *context)
{
    union rrc_result_error_inner einner = {0};
    struct rrc_result res = {.err = alloc_error(ESOURCE_CORRUPTED_SETTINGSFILE, einner, context)};
    return res;
}

struct rrc_result rrc_result_create_error_corrupted_versionfile(const char *context)
{
    union rrc_result_error_inner einner = {0};
    struct rrc_result res = {.err = alloc_error(ESOURCE_CORRUPTED_VERSIONFILE, einner, context)};
    return res;
}

struct rrc_result rrc_result_create_error_misc_update(const char *context)
{
    union rrc_result_error_inner einner = {0};
    struct rrc_result res = {.err = alloc_error(ESOURCE_UPDATE_MISC, einner, context)};
    return res;
}

struct rrc_result rrc_result_create_error_corrupted_rr_xml(const char *context)
{
    union rrc_result_error_inner einner = {0};
    struct rrc_result res = {.err = alloc_error(ESOURCE_CORRUPTED_RR_XML, einner, context)};
    return res;
}

struct rrc_result rrc_result_create_error_version_mismatch(const char *context)
{

    union rrc_result_error_inner einner = {0};
    struct rrc_result res = {.err = alloc_error(ESOURCE_VERSION_MISMATCH, einner, context)};
    return res;
}

char *rrc_result_strerror(struct rrc_result result)
{
    if (!rrc_result_is_error(result))
    {
        return NULL;
    }

    switch (result.err->source)
    {
    case ESOURCE_CURL:
#ifdef RRC_PACK_PULSAR
        return "Network error.";
#else
        return (char *)curl_easy_strerror(result.err->inner.ccode);
#endif
    case ESOURCE_ERRNO:
        return strerror(result.err->inner.errnocode);
    case ESOURCE_ZIP:
        return "ZIP file error.";
    case ESOURCE_CORRUPTED_SETTINGSFILE:
        return "Corrupted settings file detected.";
    case ESOURCE_CORRUPTED_VERSIONFILE:
        return "Corrupted version file detected.";
    case ESOURCE_UPDATE_MISC:
        return "Update failed.";
    case ESOURCE_SD_CARD:
        return "SD card error.";
    case ESOURCE_WIISOCKET_INIT:
    {
        switch (result.err->inner.wiisocket_init_code)
        {
        case -1:
            return "Network initialisation already in progress.";
        case -2:
            return "Failed to initialise library.";
        case -3:
            return "Failed to initialise network.";
        case -4:
            return "Failed to register hardware in devoptab.";
        default:
            return "Unknown error code.";
        }
    }
    case ESOURCE_CORRUPTED_RR_XML:
#ifdef RRC_PACK_PULSAR
        return "Invalid or corrupted " RRC_RIIVO_XML_PATH ".";
#else
        return "Invalid or corrupted RetroRewind6.xml.";
#endif
    case ESOURCE_VERSION_MISMATCH:
        return "Version mismatch.";
    default:
        return NULL;
    }
}

#ifdef RRC_PACK_UI
void rrc_result_describe(struct rrc_result result, char *out, int size)
{
    const char *what = rrc_result_strerror(result);
    const char *more = rrc_result_is_error(result) ? result.err->context : NULL;
    if (what == NULL)
        what = "Error";
    int length = strlen(what);
    while (length > 0 && (what[length - 1] == '.' || what[length - 1] == ' '))
        length--;
    int more_length = more != NULL ? strlen(more) : 0;
    while (more_length > 0 && (more[more_length - 1] == ' ' || more[more_length - 1] == '\n'))
        more_length--;
    if (more_length == 0)
    {
        snprintf(out, size, "%.*s.", length, what);
        return;
    }
    bool is_sentence = strchr(".!?", more[more_length - 1]) != NULL;
    int used = snprintf(out, size, is_sentence ? "%.*s. " : "%.*s (", length, what);
    if (used < 0 || used >= size - 3)
        return;
    for (int i = 0; i < more_length && used < size - 3; i++)
    {
        char c = more[i] == '\n' ? ' ' : more[i];
        if (c == ' ' && out[used - 1] == ' ')
            continue;
        out[used++] = c;
    }
    if (!is_sentence)
    {
        out[used++] = ')';
        out[used++] = '.';
    }
    out[used] = '\0';
}
#endif

void rrc_result_error_check_error_normal(struct rrc_result result, void *xfb)
{
    if (!rrc_result_is_error(result))
    {
        return;
    }

#ifdef RRC_PACK_UI
    {
        /* (the console's two lines "Error: ..." and "Additional info: ..." as a window's title and one sentence) */
        char detail[384];
        rrc_result_describe(result, detail, sizeof(detail));
        char *lines[] = {"Something went wrong.", "", detail};
        rrc_prompt_1_option(xfb, lines, 3, "OK");
        rrc_result_free(result);
        return;
    }
#endif

    int rows, cols;
    CON_GetMetrics(&cols, &rows);
    char line1[cols];
    snprintf(line1, cols, "Error: %s", rrc_result_strerror(result));

    char *newline_ptr = strchr((char *)result.err->context, '\n');
    if(newline_ptr) {
        *newline_ptr = '\0';
    }

    char *lines[] = {
        line1,
        "",
        "Additional info:",
        (char *)result.err->context,
        newline_ptr ? newline_ptr + 1 : ""
    };

    rrc_prompt_1_option(xfb, lines, 5, "OK");
    rrc_result_free(result);
}

void rrc_result_error_check_error_fatal(struct rrc_result result)
{
    if (!rrc_result_is_error(result))
    {
        return;
    }

#ifdef RRC_PACK_UI
    char detail[384];
    rrc_result_describe(result, detail, sizeof(detail));
    char *lines[] = {"The launcher can't go on.", "", detail, "", "Please check your installation of " RRC_PACK_NAME "."};
    rrc_ui_end_with_error(lines, 5, RRC_RESULT_FATAL_SPLASH_TIME_SEC);
#endif

    const int origin_row = 0;

    rrc_con_clear(false);

    rrc_con_print_text_centered(origin_row, RRC_CON_ANSI_FG_BRIGHT_RED "A fatal error has occurred!");
    rrc_con_cursor_seek_to(origin_row + 2, 0);
    printf(RRC_CON_ANSI_FG_BRIGHT_RED "Error: " RRC_CON_ANSI_FG_WHITE "%s\n", rrc_result_strerror(result));
    printf(RRC_CON_ANSI_FG_BRIGHT_CYAN "Additional info: " RRC_CON_ANSI_FG_WHITE "%s\n", result.err->context);
#ifdef RRC_PACK_PULSAR
    printf("\n\nPlease check your installation of " RRC_PACK_NAME ".\nThe launcher will exit in %i seconds.", RRC_RESULT_FATAL_SPLASH_TIME_SEC);
#else
    printf("\n\nPlease check your installation of Retro Rewind.\nThe launcher will exit in %i seconds.", RRC_RESULT_FATAL_SPLASH_TIME_SEC);
#endif

    rrc_usleep(RRC_RESULT_FATAL_SPLASH_TIME_SEC * 1000 * 1000);

    exit(1);
}

void rrc_result_free(struct rrc_result result)
{
    if (result.err)
    {
        free(result.err);
    }
}
