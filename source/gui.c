/*
    gui.c - implementation for initialisation and layout of gui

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

    `rrc_gui_video_fix' uses code adapted from Brainslug:
    Copyright (C) 2014, Alex Chadwick

    Permission is hereby granted, free of charge, to any person obtaining a copy
    of this software and associated documentation files (the "Software"), to deal
    in the Software without restriction, including without limitation the rights
    to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
    copies of the Software, and to permit persons to whom the Software is
    furnished to do so, subject to the following conditions:

    The above copyright notice and this permission notice shall be included in
    all copies or substantial portions of the Software.

    THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
    IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
    FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
    AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
    LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
    OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
    SOFTWARE.
*/

#include <stdlib.h>
#include <string.h>

#include "gui.h"
#include "pngu/pngu.h"
#include "util.h"

#define _RRC_GUI_CON_START_X_4_3 70
#define _RRC_GUI_CON_START_Y_4_3 114
#include <ogc/libversion.h>
// The console is 502 x 300 pixels. libogc 2's CON_Init takes that size; libogc 3's takes the window's right and bottom edge instead
// (seen with 3.2.1: given the size, the console had 54 x 11 characters in place of 62 x 18, and long prompts ran out of it).
#if defined(_V_MAJOR_) && _V_MAJOR_ >= 3
#define _RRC_GUI_CON_WIDTH_4_3 (_RRC_GUI_CON_START_X_4_3 + 502)
#define _RRC_GUI_CON_HEIGHT_4_3 (_RRC_GUI_CON_START_Y_4_3 + 300)
#else
#define _RRC_GUI_CON_WIDTH_4_3 502
#define _RRC_GUI_CON_HEIGHT_4_3 300
#endif

void rrc_gui_xfb_alloc(void **xfb, bool sys_stdio_report)
{
    // Initialise the video system
    VIDEO_Init();

    // Obtain the preferred video mode from the system
    // This will correspond to the settings in the Wii menu
    GXRModeObj *rmode = rrc_gui_get_video_mode();
    // Allocate memory for the display in the uncached region
    *xfb = MEM_K0_TO_K1(SYS_AllocateFramebuffer(rmode));

    SYS_STDIO_Report(sys_stdio_report);

    VIDEO_SetBlack(true);
}

/* The screen the console is drawn in right now, for what is drawn beside its text (rrc_gui_draw_bar) */
static void *console_xfb = NULL;

void rrc_gui_display_con(void *xfb, bool clear_console)
{
    GXRModeObj *rmode = rrc_gui_get_video_mode();
    console_xfb = xfb;

    // Set up the video registers with the chosen mode
    VIDEO_Configure(rmode);
    // Tell the video hardware where our display memory is
    VIDEO_SetNextFramebuffer(xfb);
    // Make the display visible
    VIDEO_SetBlack(false);
    if (clear_console)
        VIDEO_ClearFrameBuffer(rmode, xfb, COLOR_BLACK);
    // Flush the video register changes to the hardware
    VIDEO_Flush();
    // Wait for Video setup to complete
    VIDEO_WaitVSync();
    if (rmode->viTVMode & VI_NON_INTERLACE)
        VIDEO_WaitVSync();

    /*
        CON_Init always clears the part of xfb being used by the console
        so we have to save xfb, init the console, and then restore xfb
        if we don't want to clear the console
    */
    if (!clear_console)
    {
        int fbsize = VIDEO_GetFrameBufferSize(rmode);
        char *saved = malloc(fbsize);
        memcpy(saved, xfb, fbsize);

        CON_Init(
            xfb,
            _RRC_GUI_CON_START_X_4_3,
            _RRC_GUI_CON_START_Y_4_3,
            _RRC_GUI_CON_WIDTH_4_3,
            _RRC_GUI_CON_HEIGHT_4_3,
            rmode->fbWidth * VI_DISPLAY_PIX_SZ);

        memcpy(xfb, saved, fbsize);
        free(saved);
    }
    else
    {
        CON_Init(
            xfb,
            _RRC_GUI_CON_START_X_4_3,
            _RRC_GUI_CON_START_Y_4_3,
            _RRC_GUI_CON_WIDTH_4_3,
            _RRC_GUI_CON_HEIGHT_4_3,
            rmode->fbWidth * VI_DISPLAY_PIX_SZ);
    }
}

/* Two neighbouring pixels of the screen, which holds brightness for each and colour for the pair */
static u32 pixel_pair(int r, int g, int b)
{
    int y = (77 * r + 150 * g + 29 * b) >> 8;
    int cb = ((-43 * r - 85 * g + 128 * b) >> 8) + 128;
    int cr = ((128 * r - 107 * g - 21 * b) >> 8) + 128;
    y = 16 + ((y * 219) >> 8);
    cb = 16 + (((cb < 0 ? 0 : cb > 255 ? 255 : cb) * 224) >> 8);
    cr = 16 + (((cr < 0 ? 0 : cr > 255 ? 255 : cr) * 224) >> 8);
    return ((u32)y << 24) | ((u32)cb << 16) | ((u32)y << 8) | (u32)cr;
}

#define _RRC_GUI_BAR_PAD 16
#define _RRC_GUI_BAR_HEIGHT 12

void rrc_gui_draw_bar(int row, int percent)
{
    if (console_xfb == NULL)
        return;
    GXRModeObj *rmode = rrc_gui_get_video_mode();
    /* (the console's cells are 8 x 16 pixels) */
    int x0 = (_RRC_GUI_CON_START_X_4_3 + _RRC_GUI_BAR_PAD) & ~1;
    int x1 = (_RRC_GUI_CON_START_X_4_3 + 502 - _RRC_GUI_BAR_PAD) & ~1;
    /* (rows as the console's cursor counts them: its first one is 1) */
    int y0 = _RRC_GUI_CON_START_Y_4_3 + (row - 1) * 16 + (16 - _RRC_GUI_BAR_HEIGHT) / 2;
    if (x1 > rmode->fbWidth || y0 < 0 || y0 + _RRC_GUI_BAR_HEIGHT > rmode->xfbHeight)
        return;
    if (percent < 0)
        percent = 0;
    if (percent > 100)
        percent = 100;

    int inner0 = x0 + 4, inner1 = x1 - 4;
    int filled = inner0 + (((inner1 - inner0) * percent / 100) & ~1);

    /* From magenta at the start through violet, blue and cyan to green at the end: the hue goes from 310 to 135 degrees
       (with 240 steps to a sector of 60 degrees: 1240 down to 540), at a fixed strength and brightness. */
    int hue = 1240 - 7 * percent;
    int sector = hue / 240, f = hue % 240;
    int v = 245, p = 39, q = v - (v - p) * f / 240, u = p + (v - p) * f / 240;
    int fill_r, fill_g, fill_b;
    switch (sector)
    {
    case 2:
        fill_r = p, fill_g = v, fill_b = u;
        break;
    case 3:
        fill_r = p, fill_g = q, fill_b = v;
        break;
    case 4:
        fill_r = u, fill_g = p, fill_b = v;
        break;
    default:
        fill_r = v, fill_g = p, fill_b = q;
        break;
    }
    u32 *screen = (u32 *)console_xfb;
    int pairs_per_row = rmode->fbWidth / 2;
    for (int y = 0; y < _RRC_GUI_BAR_HEIGHT; y++)
    {
        u32 *line = screen + (y0 + y) * pairs_per_row;
        bool is_edge_row = y < 2 || y >= _RRC_GUI_BAR_HEIGHT - 2;
        for (int x = x0; x < x1; x += 2)
        {
            u32 colour;
            if (is_edge_row || x < x0 + 2 || x >= x1 - 2)
                colour = pixel_pair(214, 214, 224); /* the frame */
            else if (x < inner0 || x >= inner1 || y < 3 || y >= _RRC_GUI_BAR_HEIGHT - 3)
                colour = pixel_pair(0, 0, 0); /* a thin gap inside it */
            else if (x < filled)
            {
                /* one colour for how far it is, lighter along the top (the game's own download bar does the same) */
                int r = fill_r, g = fill_g, b = fill_b;
                if (y < 5)
                {
                    r += (255 - r) * 2 / 5;
                    g += (255 - g) * 2 / 5;
                    b += (255 - b) * 2 / 5;
                }
                colour = pixel_pair(r, g, b);
            }
            else
                colour = pixel_pair(30, 30, 36); /* not yet */
            line[x / 2] = colour;
        }
    }
}

#ifdef RRC_PACK_PULSAR
/*
    Pack mode: the banner is decoded once and kept as the screen has it, so that a prompt's screen needs no second decoding, and
    so that it can be drawn around the console without wiping the console's text. Which one: for a console set to 16:9 a
    picture that was drawn wider and squeezed (the TV stretches it back), if the pack's build has one (RRC_PACK_BANNER_WIDE);
    and from the SD card rather than the built-in one, if the pack brings its own (RRC_PACK_LOOK_DIR): a pack's look can
    then change with the pack.
*/
#define _RRC_GUI_BANNER_WIDTH 640
#define _RRC_GUI_BANNER_MAX_HEIGHT 576
/* The two pictures' names in RRC_PACK_LOOK_DIR. A pack whose launcher once drew something else on them names other files
   for a new look: an older launcher on the same card then still finds the pictures that were made for it. */
#ifndef RRC_PACK_LOOK_NARROW
#define RRC_PACK_LOOK_NARROW "banner4_3.png"
#define RRC_PACK_LOOK_WIDE "banner16_9.png"
#endif
static u8 *banner_pixels = NULL;
static int banner_height = 0;

#if defined(RRC_PACK_BANNER_WIDE) || defined(RRC_PACK_LOOK_DIR)
static bool is_wide_screen(void)
{
    return CONF_GetAspectRatio() == CONF_ASPECT_16_9;
}
#endif

/* Takes the picture of `ctx' (which it releases) as the banner, if it is one this screen can show */
static bool take_banner(IMGCTX ctx)
{
    PNGUPROP prop;
    bool taken = false;
    if (ctx != NULL && PNGU_GetImageProperties(ctx, &prop) == PNGU_OK && prop.imgWidth == _RRC_GUI_BANNER_WIDTH && prop.imgHeight >= 2 &&
        prop.imgHeight <= _RRC_GUI_BANNER_MAX_HEIGHT)
    {
        u8 *pixels = malloc(prop.imgWidth * prop.imgHeight * VI_DISPLAY_PIX_SZ);
        if (pixels != NULL && PNGU_DecodeToYCbYCr(ctx, prop.imgWidth, prop.imgHeight, pixels, 0) == PNGU_OK)
        {
#ifdef RRC_PACK_UI
            /* (the decoder uses all values from 0 to 255; a TV's black is 16 and its white 235, as in ui.c's colours) */
            for (u32 i = 0; i < prop.imgWidth * prop.imgHeight * VI_DISPLAY_PIX_SZ; i++)
                pixels[i] = i & 1 ? 128 + (((pixels[i] - 128) * 224) >> 8) : 16 + ((pixels[i] * 219) >> 8);
#endif
            free(banner_pixels);
            banner_pixels = pixels;
            banner_height = prop.imgHeight;
            taken = true;
        }
        else
            free(pixels);
    }
    if (ctx != NULL)
        PNGU_ReleaseImageContext(ctx);
    return taken;
}

#ifdef RRC_PACK_UI
const u8 *rrc_gui_get_banner(void)
{
    return banner_height >= 480 ? banner_pixels : NULL;
}

bool rrc_gui_is_wide(void)
{
    return is_wide_screen();
}
#endif

/* The kept banner onto a screen; `around_console': everything but the console's own rectangle, whose text stays */
static void draw_banner(void *xfb, bool around_console)
{
#ifdef RRC_PACK_UI
    /* (the drawn screen puts it under whatever it shows next) */
    return;
#endif
    GXRModeObj *rmode = rrc_gui_get_video_mode();
    if (banner_pixels == NULL || rmode->fbWidth < _RRC_GUI_BANNER_WIDTH)
        return;
    int rows = banner_height < rmode->xfbHeight ? banner_height : rmode->xfbHeight;
    int row_bytes = _RRC_GUI_BANNER_WIDTH * VI_DISPLAY_PIX_SZ;
    int left_bytes = _RRC_GUI_CON_START_X_4_3 * VI_DISPLAY_PIX_SZ;
    int right_start = (_RRC_GUI_CON_START_X_4_3 + 502) * VI_DISPLAY_PIX_SZ;
    for (int y = 0; y < rows; y++)
    {
        u8 *to = (u8 *)xfb + y * rmode->fbWidth * VI_DISPLAY_PIX_SZ;
        const u8 *from = banner_pixels + y * row_bytes;
        if (around_console && y >= _RRC_GUI_CON_START_Y_4_3 && y < _RRC_GUI_CON_START_Y_4_3 + 300)
        {
            memcpy(to, from, left_bytes);
            memcpy(to + right_start, from + right_start, row_bytes - right_start);
        }
        else
            memcpy(to, from, row_bytes);
    }
}

int rrc_gui_display_banner(void *xfb)
{
    if (banner_pixels == NULL)
    {
        extern char banner4_3[];
#ifdef RRC_PACK_BANNER_WIDE
        extern char banner16_9[];
        if (!is_wide_screen() || !take_banner(PNGU_SelectImageFromBuffer(banner16_9)))
#endif
            take_banner(PNGU_SelectImageFromBuffer(banner4_3));
    }
    if (banner_pixels == NULL)
        return -1;
    draw_banner(xfb, false);
    return 0;
}

void rrc_gui_load_pack_banner(void *xfb)
{
#ifdef RRC_PACK_LOOK_DIR
    if (take_banner(PNGU_SelectImageFromDevice(is_wide_screen() ? RRC_PACK_LOOK_DIR "/" RRC_PACK_LOOK_WIDE : RRC_PACK_LOOK_DIR "/" RRC_PACK_LOOK_NARROW)) ||
        (is_wide_screen() && take_banner(PNGU_SelectImageFromDevice(RRC_PACK_LOOK_DIR "/" RRC_PACK_LOOK_NARROW))))
        draw_banner(xfb, true);
#endif
}
#else
int _rrc_gui_draw_banner(void *xfb, char *banner, GXRModeObj *rmode)
{
    IMGCTX ctx = NULL;
    PNGUPROP imgProp;
    s32 ret = -1;

    /* Select PNG data */
    ctx = PNGU_SelectImageFromBuffer(banner);
    if (!ctx)
    {
        ret = -1;
        goto out;
    }

    /* Get image properties */
    ret = PNGU_GetImageProperties(ctx, &imgProp);
    if (ret != PNGU_OK)
    {
        ret = -1;
        goto out;
    }

    PNGU_DECODE_TO_COORDS_YCbYCr(ctx, 0, 0, imgProp.imgWidth, imgProp.imgHeight, rmode->fbWidth, rmode->xfbHeight, xfb);

    ret = 0;

out:
    /* Free memory */
    if (ctx)
        PNGU_ReleaseImageContext(ctx);

    return ret;
}

int rrc_gui_display_banner(void *xfb)
{
    GXRModeObj *rmode = rrc_gui_get_video_mode();
    extern char banner4_3[];
    return _rrc_gui_draw_banner(xfb, banner4_3, rmode);
}
#endif

/* set video mode in appropriate memory map value */
void _rrc_gui_set_mm_video_mode(int mode)
{
    *((u32 *)0x800000CC) = mode;
    rrc_invalidate_cache((void *)0x800000CC, 1);
}

GXRModeObj *rrc_gui_get_video_mode()
{
    return VIDEO_GetPreferredMode(NULL);
}

/*
    This code is part of Brainslug, adapted for this channel.
    See copyright notice at the start of this file.

    https://github.com/Chadderz121/brainslug-wii/blob/8ca49384452dcb7d41e90d002ba0f85b4e57bf57/src/apploader/apploader.c#L114
*/
void rrc_gui_video_fix(char region)
{
    /* Get video mode configuration */
    bool progressive = (CONF_GetProgressiveScan() > 0) && VIDEO_HaveComponentCable();
    bool PAL60 = CONF_GetEuRGB60() > 0;
    u32 tvmode = CONF_GetVideo();

    int r_rmode_reg = 0;
    void *r_rmode = VIDEO_GetPreferredMode(0);

    switch (tvmode)
    {
    case CONF_VIDEO_PAL:
        r_rmode_reg = PAL60 ? VI_EURGB60 : VI_PAL;
        r_rmode = progressive ? &TVEurgb60Hz480Prog : (PAL60 ? &TVEurgb60Hz480IntDf : &TVPal528IntDf);
        break;

    case CONF_VIDEO_MPAL:
        r_rmode_reg = VI_MPAL;
        r_rmode = progressive ? &TVEurgb60Hz480Prog : &TVMpal480IntDf;
        break;

    case CONF_VIDEO_NTSC:
        r_rmode_reg = VI_NTSC;
        r_rmode = progressive ? &TVNtsc480Prog : &TVNtsc480IntDf;
        break;
    }

    switch (region)
    {
    case 'D':
    case 'F':
    case 'P':
    case 'X':
    case 'Y':
        r_rmode_reg = PAL60 ? VI_EURGB60 : VI_PAL;
        r_rmode = progressive ? &TVEurgb60Hz480Prog : (PAL60 ? &TVEurgb60Hz480IntDf : &TVPal528IntDf);
        break;
    case 'E':
    case 'J':
    case 'K':
        r_rmode_reg = VI_NTSC;
        r_rmode = progressive ? &TVNtsc480Prog : &TVNtsc480IntDf;
    }

    (*(volatile unsigned int *)0x800000cc) = r_rmode_reg;
    rrc_invalidate_cache((void *)0x800000cc, 4);

    if (r_rmode != 0)
    {
        VIDEO_Configure(r_rmode);
    }

    VIDEO_SetBlack(true);
    VIDEO_Flush();
    VIDEO_WaitVSync();
    VIDEO_WaitVSync();
}
