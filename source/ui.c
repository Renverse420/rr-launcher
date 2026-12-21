/*
    ui.c - the drawn screen of the pack mode: menu rows, windows and a bar in place of the text console (ui.h)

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

#include "ui.h"

#ifdef RRC_PACK_UI

#include <gccore.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "console.h"
#include "gui.h"
#include "util.h"

/*
    How it works: a screen is put together in memory (`canvas', 640 x 480, in the form the video hardware wants: for each pair of
    pixels two brightnesses and one colour) and then copied to the screen in one go, so nothing flickers. Places and sizes are
    those of a 4:3 screen of 480 lines. For a console set to 16:9 the screen is 854 wide instead and everything is drawn a quarter
    narrower: the TV makes it wider again. On a 50 Hz screen, which has more lines, the picture is stretched to them.
*/
#define UI_WIDTH 640
#define UI_HEIGHT 480
#define ROW_BYTES (UI_WIDTH * 2)

/* ---------------- the colours, which a pack's header can set ---------------- */

/* the chosen entry or button: from top to bottom, its rim, and the dark edge of the letters on it */
#ifndef RRC_UI_CHOSEN_TOP
#define RRC_UI_CHOSEN_TOP 250, 158, 36
#define RRC_UI_CHOSEN_BOTTOM 232, 84, 22
#define RRC_UI_CHOSEN_RIM 255, 226, 150
#define RRC_UI_CHOSEN_SHADE 92, 30, 6
#endif
/* the letters on the chosen one (dark ones for a pack whose chosen entry is light) */
#ifndef RRC_UI_CHOSEN_TEXT
#define RRC_UI_CHOSEN_TEXT 255, 255, 255
#endif
/* a window's title and a warning */
#ifndef RRC_UI_TITLE
#define RRC_UI_TITLE 255, 206, 96
#endif
/* the bar, when it starts and when it is full */
#ifndef RRC_UI_BAR_START
#define RRC_UI_BAR_START 238, 82, 26
#define RRC_UI_BAR_END 255, 200, 48
#endif
/* RRC_UI_BAR_HUES from, to (degrees on the colour wheel): the bar's colour goes around the wheel that way instead, as the bar in
   Luminous Redux's own download window does */

/* RRC_UI_LINES: the other look, for a pack whose own menus are black with thin light lines (Luminous Redux). Nothing is round:
   an entry or a button is a black box with a line around it, whose upper and lower line stick out at the ends; a window is a
   dark frame around a chequered inside, with its buttons under it; the bar is a box. What an entry says while it is chosen
   stands at the right above the picture's lower line, where the game's menus have it, and the versions under that line. The
   picture has to leave room for that: its lower line at y = 435, higher only left of x = 216 (of 640; the buttons' hints are
   there), its upper bar not below y = 88. Nothing that has to be read is on the outermost 22 lines, which an old TV may not show. */
#ifdef RRC_UI_LINES
/* what is not chosen: its line and its letters */
#ifndef RRC_UI_PLAIN_LINE
#define RRC_UI_PLAIN_LINE 122, 122, 132
#define RRC_UI_PLAIN_TEXT 186, 184, 176
#endif
#endif

struct colour
{
    int y, cb, cr;
};

static struct colour rgb(int r, int g, int b)
{
    struct colour c;
    c.y = 16 + ((((77 * r + 150 * g + 29 * b) >> 8) * 219) >> 8);
    c.cb = 128 + ((((-43 * r - 85 * g + 128 * b) >> 8) * 224) >> 8);
    c.cr = 128 + ((((128 * r - 107 * g - 21 * b) >> 8) * 224) >> 8);
    return c;
}

/* part: 0 the first one, 1 the second */
static struct colour mix(struct colour a, struct colour b, float part)
{
    struct colour c;
    c.y = a.y + (int)((b.y - a.y) * part);
    c.cb = a.cb + (int)((b.cb - a.cb) * part);
    c.cr = a.cr + (int)((b.cr - a.cr) * part);
    return c;
}

#ifdef RRC_UI_BAR_HUES
/* a full colour of the wheel, a little softened */
static struct colour hue(float degrees)
{
    float h = fmodf(degrees, 360.0f);
    if (h < 0.0f)
        h += 360.0f;
    float x = 1.0f - fabsf(fmodf(h / 60.0f, 2.0f) - 1.0f);
    float r = 0.0f, g = 0.0f, b = 0.0f;
    if (h < 60.0f)
        r = 1.0f, g = x;
    else if (h < 120.0f)
        r = x, g = 1.0f;
    else if (h < 180.0f)
        g = 1.0f, b = x;
    else if (h < 240.0f)
        g = x, b = 1.0f;
    else if (h < 300.0f)
        r = x, b = 1.0f;
    else
        r = 1.0f, b = x;
    /* (the wheel's blue is much darker than its other colours: what is dark is made lighter) */
    float light = 0.30f * r + 0.59f * g + 0.11f * b;
    float lift = light < 0.42f ? (0.42f - light) * 0.75f : 0.0f;
    r += (1.0f - r) * lift;
    g += (1.0f - g) * lift;
    b += (1.0f - b) * lift;
    return rgb(46 + (int)(r * 209.0f), 46 + (int)(g * 209.0f), 46 + (int)(b * 209.0f));
}

static struct colour bar_colour(float part)
{
    static const float hues[2] = {RRC_UI_BAR_HUES};
    return hue(hues[0] + (hues[1] - hues[0]) * part);
}
#else
#define bar_colour(part) mix(rgb(RRC_UI_BAR_START), rgb(RRC_UI_BAR_END), part)
#endif

#define WHITE rgb(255, 255, 255)
#define TEXT rgb(236, 238, 244)
#define FAINT rgb(166, 170, 186)
#define DARK rgb(12, 12, 16)

/* ---------------- the canvas ---------------- */

static void *screen = NULL;
static u8 *canvas = NULL;
static float squeeze = 1.0f; /* 0.75 for 16:9 */
static float ui_width = 640.0f;

void rrc_ui_init(void *xfb)
{
    screen = xfb;
    if (canvas == NULL)
        canvas = malloc(UI_HEIGHT * ROW_BYTES);
    if (rrc_gui_is_wide())
    {
        squeeze = 0.75f;
        ui_width = 640.0f / 0.75f;
    }
}

static void blend(u8 *to, int value, int strength)
{
    *to += ((value - *to) * strength + 128) >> 8;
}

/* One row of a shape or of letters: how much of each pixel it covers (0 to 255), in one colour; strength: 256 is all of it */
static void put_row(int x, int y, const u8 *cover, int count, struct colour c, int strength)
{
    if (y < 0 || y >= UI_HEIGHT)
        return;
    if (x < 0)
    {
        cover -= x;
        count += x;
        x = 0;
    }
    if (count > UI_WIDTH - x)
        count = UI_WIDTH - x;
    u8 *line = canvas + y * ROW_BYTES;
    int end = x + count;
    for (int pair = x & ~1; pair < end; pair += 2)
    {
        int first = pair >= x ? cover[pair - x] : 0;
        int second = pair + 1 < end ? cover[pair + 1 - x] : 0;
        if ((first | second) == 0)
            continue;
        first = (first * strength + 127) / 255;
        second = (second * strength + 127) / 255;
        u8 *at = line + pair * 2;
        blend(at, c.y, first);
        blend(at + 2, c.y, second);
        blend(at + 1, c.cb, (first + second) >> 1);
        blend(at + 3, c.cr, (first + second) >> 1);
    }
}

/* The canvas' rows from `from' up to `to' onto the screen */
static void present(int from, int to)
{
    GXRModeObj *mode = rrc_gui_get_video_mode();
    if (screen == NULL || canvas == NULL || mode->fbWidth < UI_WIDTH)
        return;
    int stride = mode->fbWidth * 2;
    int lines = mode->xfbHeight;
    if (lines == UI_HEIGHT)
    {
        for (int y = from; y < to; y++)
            memcpy((u8 *)screen + y * stride, canvas + y * ROW_BYTES, ROW_BYTES);
        return;
    }
    /* each line from the two of the picture that it lies between */
    static u32 mixed[ROW_BYTES / 4];
    for (int y = 0; y < lines; y++)
    {
        int place = (y * 2 + 1) * UI_HEIGHT * 128 / lines - 128; /* in 256ths */
        if (place < 0)
            place = 0;
        int upper = place >> 8, lower = upper + 1 < UI_HEIGHT ? upper + 1 : upper;
        if (lower < from || upper >= to)
            continue;
        int part = place & 255;
        const u8 *a = canvas + upper * ROW_BYTES, *b = canvas + lower * ROW_BYTES;
        u8 *out = (u8 *)mixed;
        for (int i = 0; i < ROW_BYTES; i++)
            out[i] = a[i] + (((b[i] - a[i]) * part) >> 8);
        memcpy((u8 *)screen + y * stride, mixed, ROW_BYTES);
    }
}

static void start_screen(void)
{
    const u8 *picture = rrc_gui_get_banner();
    if (picture != NULL)
    {
        memcpy(canvas, picture, UI_HEIGHT * ROW_BYTES);
        return;
    }
    u32 *pair = (u32 *)canvas;
    for (int i = 0; i < UI_HEIGHT * ROW_BYTES / 4; i++)
        pair[i] = 0x10801080;
}

/* ---------------- boxes and arrows ---------------- */

struct box_look
{
    struct colour top, bottom;
    int strength; /* 256: nothing shows through */
    struct colour rim;
    float rim_width; /* 0: none */
    float gloss;     /* how much lighter the upper half is, 0 to 1 */
};

static u8 covered(float distance)
{
    float part = 0.5f - distance;
    return part <= 0.0f ? 0 : part >= 1.0f ? 255 : (u8)(part * 255.0f);
}

static void draw_box(float x, float y, float width, float height, float radius, const struct box_look *look)
{
    static u8 inside[UI_WIDTH], rim[UI_WIDTH];
    int x0 = (int)floorf(x * squeeze), x1 = (int)ceilf((x + width) * squeeze);
    int y0 = (int)floorf(y), y1 = (int)ceilf(y + height);
    if (x0 < 0)
        x0 = 0;
    if (x1 > UI_WIDTH)
        x1 = UI_WIDTH;
    if (x1 <= x0)
        return;
    float middle_x = x + width / 2, middle_y = y + height / 2;
    float straight_x = width / 2 - radius, straight_y = height / 2 - radius;
    for (int row = y0; row < y1; row++)
    {
        float dy = fabsf(row + 0.5f - middle_y) - straight_y;
        for (int column = x0; column < x1; column++)
        {
            /* how far outside the box this pixel's middle is (negative: inside) */
            float dx = fabsf((column + 0.5f) / squeeze - middle_x) - straight_x;
            float distance = (dx > 0.0f && dy > 0.0f ? sqrtf(dx * dx + dy * dy) : dx > dy ? dx : dy) - radius;
            u8 all = covered(distance);
            inside[column - x0] = all;
            if (look->rim_width > 0.0f)
                rim[column - x0] = all - covered(distance + look->rim_width);
        }
        float down = (row + 0.5f - y) / height;
        struct colour c = mix(look->top, look->bottom, down < 0.0f ? 0.0f : down > 1.0f ? 1.0f : down);
        if (look->gloss > 0.0f && down < 0.48f)
            c = mix(c, WHITE, look->gloss * (1.0f - down / 0.48f * 0.55f));
        put_row(x0, row, inside, x1 - x0, c, look->strength);
        if (look->rim_width > 0.0f)
            put_row(x0, row, rim, x1 - x0, look->rim, 256);
    }
}

#define ARROW_WIDTH 11.0f

/* A triangle, its flat side upright at `x'; to the right, or to the left */
static void draw_arrow(float x, int middle, bool to_right, struct colour c)
{
    static u8 cover[UI_WIDTH];
    for (int row = -9; row < 9; row++)
    {
        float length = ARROW_WIDTH * (1.0f - fabsf(row + 0.5f) / 9.0f);
        float from = (to_right ? x : x - length) * squeeze, to = (to_right ? x + length : x) * squeeze;
        int x0 = (int)floorf(from), x1 = (int)ceilf(to);
        if (x0 < 0 || x1 > UI_WIDTH || x1 <= x0)
            continue;
        for (int column = x0; column < x1; column++)
        {
            float left = column > from ? column : from, right = column + 1 < to ? column + 1 : to;
            cover[column - x0] = right > left ? (u8)((right - left) * 255.0f) : 0;
        }
        put_row(x0, middle + row, cover, x1 - x0, c, 256);
    }
}

#ifdef RRC_UI_LINES
/* Squares in turn, as on a chequered flag: every second one in this colour */
static void draw_chequers(float x, float y, float width, float height, float square, struct colour c, int strength)
{
    static u8 cover[UI_WIDTH];
    int x0 = (int)floorf(x * squeeze), x1 = (int)ceilf((x + width) * squeeze);
    int y0 = (int)floorf(y), y1 = (int)ceilf(y + height);
    if (x0 < 0)
        x0 = 0;
    if (x1 > UI_WIDTH)
        x1 = UI_WIDTH;
    if (x1 <= x0)
        return;
    for (int row = y0; row < y1; row++)
    {
        int odd = (int)((row + 0.5f - y) / square) & 1;
        for (int column = x0; column < x1; column++)
        {
            /* four places across the pixel: on a 16:9 screen a square's edge rarely falls between two pixels */
            int sum = 0;
            for (int i = 0; i < 4; i++)
            {
                float at = (column + 0.125f + i * 0.25f) / squeeze - x;
                if (at >= 0.0f && at < width && ((int)(at / square) & 1) != odd)
                    sum++;
            }
            cover[column - x0] = (u8)(sum * 255 / 4);
        }
        put_row(x0, row, cover, x1 - x0, c, strength);
    }
}
#endif

/* ---------------- letters (assets/ui_font) ---------------- */

enum face
{
    FACE_TITLE, /* 25 pixels */
    FACE_ROW,   /* 21 */
    FACE_BODY,  /* 17 */
    FACE_SMALL  /* 14 */
};

struct font_face
{
    u16 line_height;
    u16 zero;
    u32 glyphs;
};
struct font_glyph
{
    u32 picture;
    u8 width, height;
    s8 left, top;
    u16 advance; /* in 64ths of a pixel */
    u16 zero;
};
struct font_file
{
    u32 magic;
    u16 version, face_count, first, char_count;
    u32 zero;
    struct font_face faces[];
};
extern const u8 rrc_ui_font[];

static const struct font_glyph *get_glyph(enum face face, char letter)
{
    const struct font_file *font = (const struct font_file *)rrc_ui_font;
    unsigned int index = (unsigned int)(u8)letter - font->first;
    if (index >= font->char_count)
        index = '?' - font->first;
    /* (each face is there twice, the second time for 16:9) */
    const struct font_face *f = &font->faces[face * 2 + (squeeze < 1.0f ? 1 : 0)];
    return (const struct font_glyph *)(rrc_ui_font + f->glyphs) + index;
}

static float measure(enum face face, const char *text, int length)
{
    int sum = 0;
    for (int i = 0; i < length && text[i] != '\0'; i++)
        sum += get_glyph(face, text[i])->advance;
    return sum / 64.0f / squeeze;
}

static float text_width(enum face face, const char *text)
{
    return measure(face, text, 0x7FFF);
}

/* A line of text is put together here first, so that its dark edge can be made from the whole line */
#define MASK_ROWS 48
#define MASK_BASE 34 /* the row under the letters' feet */
static u8 mask[MASK_ROWS][UI_WIDTH];
static u8 edge[MASK_ROWS][UI_WIDTH];

static void draw_text(enum face face, float x, int baseline, const char *text, struct colour c, const struct colour *shade)
{
    float pen = x * squeeze;
    int left = UI_WIDTH, right = 0;
    memset(mask, 0, sizeof(mask));
    for (; *text != '\0'; text++)
    {
        const struct font_glyph *glyph = get_glyph(face, *text);
        const u8 *picture = rrc_ui_font + glyph->picture;
        int gx = (int)floorf(pen + 0.5f) + glyph->left, gy = MASK_BASE - glyph->top;
        int row_bytes = (glyph->width + 1) / 2;
        for (int row = 0; row < glyph->height; row++)
        {
            if (gy + row < 0 || gy + row >= MASK_ROWS)
                continue;
            for (int column = 0; column < glyph->width; column++)
            {
                int at = gx + column;
                u8 two = picture[row * row_bytes + column / 2];
                u8 value = (column & 1 ? two & 15 : two >> 4) * 17;
                if (at >= 0 && at < UI_WIDTH && value > mask[gy + row][at])
                    mask[gy + row][at] = value;
            }
        }
        if (glyph->width != 0)
        {
            if (gx < left)
                left = gx;
            if (gx + glyph->width > right)
                right = gx + glyph->width;
        }
        pen += glyph->advance / 64.0f;
    }
    if (left < 2)
        left = 2;
    if (right > UI_WIDTH - 2)
        right = UI_WIDTH - 2;
    if (left >= right)
        return;

    if (shade != NULL)
    {
        /* every pixel within two of a letter's, softer at the end */
        memset(edge, 0, sizeof(edge));
        for (int dy = -2; dy <= 2; dy++)
        {
            for (int dx = -2; dx <= 2; dx++)
            {
                float far = sqrtf((dx / squeeze) * (dx / squeeze) + dy * dy);
                int weight = far <= 1.5f ? 256 : far >= 2.5f ? 0 : (int)((2.5f - far) * 256.0f);
                if (weight == 0)
                    continue;
                for (int row = 2; row < MASK_ROWS - 2; row++)
                {
                    const u8 *from = &mask[row][left];
                    u8 *to = &edge[row + dy][left + dx];
                    for (int i = 0; i < right - left; i++)
                    {
                        if (from[i] == 0)
                            continue;
                        u8 value = (from[i] * weight) >> 8;
                        if (value > to[i])
                            to[i] = value;
                    }
                }
            }
        }
        for (int row = 0; row < MASK_ROWS; row++)
            put_row(left - 2, baseline - MASK_BASE + row, &edge[row][left - 2], right - left + 4, *shade, 256);
    }
    for (int row = 0; row < MASK_ROWS; row++)
        put_row(left, baseline - MASK_BASE + row, &mask[row][left], right - left, c, 256);
}

static void draw_text_centered(enum face face, float middle, int baseline, const char *text, struct colour c, const struct colour *shade)
{
    draw_text(face, middle - text_width(face, text) / 2, baseline, text, c, shade);
}

/* ---------------- what every screen has ---------------- */

struct hint
{
    const char *key; /* "A", "B", "HOME" */
    const char *text;
};

/* A button of the remote, drawn; returns where its text can start */
static float draw_key(float x, int middle, const char *key)
{
    struct box_look look = {rgb(250, 250, 252), rgb(196, 200, 210), 256, rgb(110, 114, 126), 1.0f, 0.0f};
    bool is_round = key[1] == '\0';
    float width = is_round ? 22.0f : text_width(FACE_SMALL, key) + 14.0f;
    draw_box(x, middle - 11, width, 22, is_round ? 11 : 6, &look);
    draw_text_centered(FACE_SMALL, x + width / 2, middle + 5, key, rgb(56, 58, 68), NULL);
    return x + width + 6.0f;
}

/* Where the hints, the versions and (RRC_UI_LINES) a menu's help are */
#ifdef RRC_UI_LINES
#define HINTS_LEFT 26.0f
#define HINTS_MIDDLE 445
#define VERSIONS_RIGHT 112.0f /* (right of them: the picture's stars) */
#define VERSIONS_BASELINE 452
#define HELP_BASELINE 425
#else
#define HINTS_LEFT 30.0f
#define HINTS_MIDDLE 446
#define VERSIONS_RIGHT 30.0f
#define VERSIONS_BASELINE 428
#endif

static void draw_hints(const struct hint *hints, int count)
{
    float x = HINTS_LEFT;
    for (int i = 0; i < count; i++)
    {
        x = draw_key(x, HINTS_MIDDLE, hints[i].key);
        draw_text(FACE_SMALL, x, HINTS_MIDDLE + 5, hints[i].text, TEXT, NULL);
        x += text_width(FACE_SMALL, hints[i].text) + 18.0f;
    }
}

static void draw_versions(void)
{
    char text[64];
    rrc_con_get_version_text(text, sizeof(text));
    draw_text(FACE_SMALL, ui_width - VERSIONS_RIGHT - text_width(FACE_SMALL, text), VERSIONS_BASELINE, text, FAINT, NULL);
}

#ifdef RRC_UI_LINES
#define WINDOW_FRAME 11.0f

/* A dark frame, chequered inside */
static void draw_window(float width, int top, int bottom)
{
    float left = (ui_width - width) / 2;
    struct box_look frame = {rgb(44, 44, 50), rgb(30, 30, 35), 256, rgb(96, 96, 106), 1.5f, 0.0f};
    struct box_look inside = {rgb(5, 5, 7), rgb(5, 5, 7), 256, rgb(5, 5, 7), 0.0f, 0.0f};
    draw_box(left, top, width, bottom - top, 4, &frame);
    draw_box(left + WINDOW_FRAME, top + WINDOW_FRAME, width - 2 * WINDOW_FRAME, bottom - top - 2 * WINDOW_FRAME, 0, &inside);
    draw_chequers(left + WINDOW_FRAME, top + WINDOW_FRAME, width - 2 * WINDOW_FRAME, bottom - top - 2 * WINDOW_FRAME, 9, rgb(27, 27, 31), 256);
}
#else
static void draw_window(float width, int top, int bottom)
{
    struct box_look look = {rgb(30, 31, 42), rgb(16, 16, 24), 232, rgb(120, 124, 144), 2.0f, 0.0f};
    draw_box((ui_width - width) / 2, top, width, bottom - top, 14, &look);
}
#endif

#ifndef RRC_UI_LINES
static struct box_look chosen_look(void)
{
    struct box_look look = {rgb(RRC_UI_CHOSEN_TOP), rgb(RRC_UI_CHOSEN_BOTTOM), 256, rgb(RRC_UI_CHOSEN_RIM), 2.0f, 0.30f};
    return look;
}

/* a soft light around the chosen one */
static void draw_glow(float x, float y, float width, float height, float radius)
{
    struct box_look look = {rgb(RRC_UI_CHOSEN_RIM), rgb(RRC_UI_CHOSEN_TOP), 90, WHITE, 0.0f, 0.0f};
    draw_box(x - 3, y - 3, width + 6, height + 6, radius + 3, &look);
}
#endif

/* A button or a menu's entry, without what it says. `plain': how one that is not chosen looks (for the look with lines that is fixed) */
static void draw_entry_box(float x, float y, float width, float height, float radius, bool is_chosen, struct box_look plain)
{
#ifdef RRC_UI_LINES
    struct colour line = is_chosen ? rgb(RRC_UI_CHOSEN_RIM) : rgb(RRC_UI_PLAIN_LINE);
    float thick = is_chosen ? 3.0f : 2.0f, out = 6.0f;
    (void)radius;
    (void)plain;
    if (is_chosen)
    {
        /* a light around it, fainter further out */
        for (int i = 3; i >= 1; i--)
        {
            struct box_look glow = {line, line, 14 + (3 - i) * 12, line, 0.0f, 0.0f};
            draw_box(x - i * 2.5f, y - i * 2.5f, width + i * 5.0f, height + i * 5.0f, i * 2.5f, &glow);
        }
    }
    struct box_look box = {rgb(RRC_UI_CHOSEN_TOP), rgb(RRC_UI_CHOSEN_BOTTOM), is_chosen ? 250 : 222, line, 0.0f, 0.0f};
    if (!is_chosen)
        box.top = box.bottom = rgb(4, 4, 6);
    struct box_look stroke = {line, line, 256, line, 0.0f, 0.0f};
    draw_box(x, y, width, height, 0, &box);
    draw_box(x, y, thick, height, 0, &stroke);
    draw_box(x + width - thick, y, thick, height, 0, &stroke);
    draw_box(x - out, y, width + 2 * out, thick, 0, &stroke);
    draw_box(x - out, y + height - thick, width + 2 * out, thick, 0, &stroke);
#else
    if (is_chosen)
    {
        plain = chosen_look();
        draw_glow(x, y, width, height, radius);
    }
    draw_box(x, y, width, height, radius, &plain);
#endif
}

/* what a button or an entry says; and the edge around a screen's big line and around a window's title (in the look with lines a
   grey one, as the game's own letters have it) */
#ifdef RRC_UI_LINES
#define ENTRY_TEXT(is_chosen) ((is_chosen) ? rgb(RRC_UI_CHOSEN_TEXT) : rgb(RRC_UI_PLAIN_TEXT))
#define BIG_EDGE rgb(118, 118, 126)
#define TITLE_EDGE rgb(108, 104, 92)
#else
#define ENTRY_TEXT(is_chosen) ((is_chosen) ? rgb(RRC_UI_CHOSEN_TEXT) : WHITE)
#define BIG_EDGE DARK
#define TITLE_EDGE DARK
#endif

/* ---------------- the screen with a bar ---------------- */

#define BAR_TOP 232
#define BAR_HEIGHT 20
#define BAR_WIDTH 440.0f
#define BAR_ROWS_FROM (BAR_TOP - 2)
#define BAR_ROWS_TO (BAR_TOP + BAR_HEIGHT + 34)

/* What this screen shows now: while only the bar moves, only its rows are drawn again, over a copy of what lies under them */
static struct
{
    bool is_up;
    char title[64];
    char note[96];
    bool is_warning;
    bool has_keys;
    u8 *under;
} bar_screen;

static void draw_bar(float part, const char *number)
{
    float left = (ui_width - BAR_WIDTH) / 2;
    if (part < 0.0f)
        part = 0.0f;
    if (part > 1.0f)
        part = 1.0f;
#ifdef RRC_UI_LINES
    struct box_look frame = {rgb(4, 4, 6), rgb(4, 4, 6), 256, rgb(240, 240, 244), 2.0f, 0.0f};
    draw_box(left, BAR_TOP, BAR_WIDTH, BAR_HEIGHT, 0, &frame);
    float length = (BAR_WIDTH - 8) * part, height = BAR_HEIGHT - 8;
    if (length >= 1.0f)
    {
        struct colour c = bar_colour(part);
        struct box_look fill = {c, mix(c, rgb(0, 0, 0), 0.10f), 256, c, 0.0f, 0.22f};
        draw_box(left + 4, BAR_TOP + 4, length, height, 0, &fill);
    }
#else
    struct box_look frame = {rgb(14, 14, 20), rgb(28, 28, 38), 244, rgb(206, 208, 220), 2.0f, 0.0f};
    draw_box(left, BAR_TOP, BAR_WIDTH, BAR_HEIGHT, BAR_HEIGHT / 2, &frame);
    float length = (BAR_WIDTH - 8) * part, height = BAR_HEIGHT - 8;
    if (length >= height) /* (its ends are round: no shorter than that) */
    {
        struct colour c = bar_colour(part);
        struct box_look fill = {c, mix(c, rgb(0, 0, 0), 0.14f), 256, c, 0.0f, 0.35f};
        draw_box(left + 4, BAR_TOP + 4, length, height, height / 2, &fill);
    }
#endif
    if (number != NULL)
    {
        struct colour dark = DARK;
        draw_text_centered(FACE_BODY, ui_width / 2, BAR_TOP + BAR_HEIGHT + 24, number, WHITE, &dark);
    }
}

static void show_bar_screen(const char *title, const char *note, bool is_warning, bool has_keys, float part, const char *number)
{
    if (canvas == NULL)
        return;
    struct colour big_edge = BIG_EDGE;
    const size_t under_size = (BAR_ROWS_TO - BAR_ROWS_FROM) * ROW_BYTES;
    bool is_same = bar_screen.is_up && bar_screen.under != NULL && bar_screen.is_warning == is_warning && bar_screen.has_keys == has_keys &&
                   strncmp(bar_screen.title, title, sizeof(bar_screen.title) - 1) == 0 && strncmp(bar_screen.note, note, sizeof(bar_screen.note) - 1) == 0;
    if (is_same)
        memcpy(canvas + BAR_ROWS_FROM * ROW_BYTES, bar_screen.under, under_size);
    else
    {
        start_screen();
        draw_window(520, 150, has_keys ? 344 : 330);
        draw_text_centered(FACE_TITLE, ui_width / 2, 206, title, WHITE, &big_edge);
        if (has_keys)
        {
            float x = draw_key(ui_width / 2 - 150, 306, "A");
            draw_text(FACE_BODY, x + 2, 312, "Start now", TEXT, NULL);
            x = draw_key(ui_width / 2 + 40, 306, "B");
            draw_text(FACE_BODY, x + 2, 312, "Settings", TEXT, NULL);
            static const struct hint hints[] = {{"HOME", "Exit"}};
            draw_hints(hints, 1);
        }
        else
            draw_text_centered(FACE_SMALL, ui_width / 2, 308, note, is_warning ? rgb(RRC_UI_TITLE) : FAINT, NULL);
        draw_versions();
        snprintf(bar_screen.title, sizeof(bar_screen.title), "%s", title);
        snprintf(bar_screen.note, sizeof(bar_screen.note), "%s", note);
        bar_screen.is_warning = is_warning;
        bar_screen.has_keys = has_keys;
        if (bar_screen.under == NULL)
            bar_screen.under = malloc(under_size);
        if (bar_screen.under != NULL)
            memcpy(bar_screen.under, canvas + BAR_ROWS_FROM * ROW_BYTES, under_size);
    }
    draw_bar(part, number);
    if (is_same)
        present(BAR_ROWS_FROM, BAR_ROWS_TO);
    else
        present(0, UI_HEIGHT);
    bar_screen.is_up = true;
}

void rrc_ui_progress(const char *action, int percent)
{
    /* What the console says is for somebody who knows what a DOL is. It stays, small, so that "it stops at ..." still says where. */
    static const struct
    {
        const char *action;
        const char *title;
    } words[] = {
        {"Initialise controllers", "Starting"},
        {"Load settings", "Starting"},
        {"Initialise DVD: Read Game DOL", "Loading " RRC_PACK_NAME},
        {"Initialise DVD: Read Filesystem Table", "Loading " RRC_PACK_NAME},
        {"Initialise DVD", "Looking for the disc"}, /* (and whatever else starts like that) */
        {"Prepare For Patching", "Loading " RRC_PACK_NAME},
        {"Load Runtime Extensions", "Loading " RRC_PACK_NAME},
        {"Load Patch Information", "Loading " RRC_PACK_NAME},
        {"Patch DVD Functions", "Starting the game"},
        {"Final Preparations", "Starting the game"},
        {"Starting the launcher again", "Starting the new launcher"},
        {"Shutting Down", "Turning off"},
    };
    char number[16], title[64], note[96];
    snprintf(number, sizeof(number), "%d %%", percent);
    for (int i = 0; i < (int)(sizeof(words) / sizeof(words[0])); i++)
    {
        if (strncmp(action, words[i].action, strlen(words[i].action)) != 0)
            continue;
        show_bar_screen(words[i].title, action, false, false, percent / 100.0f, number);
        return;
    }
    /* The installer's: "v5 Beta 32: getting the files ready", perhaps with a second line about what not to do (pack_install.c) */
    const char *colon = strstr(action, ": ");
    if (colon == NULL)
    {
        show_bar_screen(action, "", false, false, percent / 100.0f, number);
        return;
    }
    const char *what = colon + 2;
    const char *more = strchr(what, '\n');
    int name_length = colon - action;
    if (strncmp(what, "putting", 7) == 0)
        snprintf(title, sizeof(title), "Putting the old files back");
    else if (strcmp(what, "installed") == 0)
        snprintf(title, sizeof(title), "%.*s is installed", name_length, action);
    else
        snprintf(title, sizeof(title), "Installing %.*s", name_length, action);
    if (more != NULL)
    {
        while (*more == '\n' || *more == ' ')
            more++;
        snprintf(note, sizeof(note), "%s", more);
    }
    else
    {
        snprintf(note, sizeof(note), "%s", what);
        if (note[0] >= 'a' && note[0] <= 'z')
            note[0] -= 'a' - 'A';
    }
    show_bar_screen(title, note, more != NULL, false, percent / 100.0f, number);
}

void rrc_ui_countdown(int ms_left, int ms_total)
{
    char title[48];
    if (ms_left < 0)
        ms_left = 0;
    snprintf(title, sizeof(title), "Starting in %d...", (ms_left + 999) / 1000);
    show_bar_screen(title, "", false, true, 1.0f - (float)ms_left / ms_total, NULL);
}

void rrc_ui_notice(const char *line)
{
    if (canvas == NULL)
        return;
    struct colour big_edge = BIG_EDGE;
    bar_screen.is_up = false;
    start_screen();
    draw_window(520, 190, 290);
    draw_text_centered(FACE_TITLE, ui_width / 2, 249, line, WHITE, &big_edge);
    draw_versions();
    present(0, UI_HEIGHT);
}

/* ---------------- windows with text ---------------- */

#define WINDOW_WIDTH 570.0f
#define TEXT_WIDTH 506.0f
#define MAX_LINES 13
#define MAX_LENGTH 96

static char broken[MAX_LINES][MAX_LENGTH];
static int broken_count;

static void add_line(const char *text, int length)
{
    if (broken_count >= MAX_LINES)
        return;
    snprintf(broken[broken_count++], MAX_LENGTH, "%.*s", length < MAX_LENGTH ? length : MAX_LENGTH - 1, text);
}

/* a paragraph into lines that fit the window */
static void break_paragraph(const char *text)
{
    while (*text != '\0')
    {
        int fits = 0, end = 0;
        while (text[end] != '\0' && measure(FACE_BODY, text, end + 1) <= TEXT_WIDTH)
        {
            end++;
            if (text[end] == ' ' || text[end] == '\0')
                fits = end;
        }
        if (fits == 0) /* a word that is longer than a line: a path */
            fits = end > 0 ? end : 1;
        add_line(text, fits);
        text += fits;
        while (*text == ' ')
            text++;
    }
}

static bool is_sentence(const char *line)
{
    int length = strlen(line);
    return length > 0 && strchr(".!?:", line[length - 1]) != NULL;
}

/* The console's layout sometimes has an empty line in the middle of a sentence: is that one at `at'? */
static bool goes_on(const char *paragraph, char *const *lines, int count, int at)
{
    if (paragraph[0] == '\0' || is_sentence(paragraph))
        return false;
    while (at < count && (lines[at] == NULL || lines[at][0] == '\0'))
        at++;
    return at < count && lines[at][0] >= 'a' && lines[at][0] <= 'z';
}

/* (`title' gets the first line if it stands alone; returns whether there is one) */
static bool break_lines(char *const *lines, int count, char *title, int title_size)
{
    static char paragraph[768];
    int at = 0;
    bool has_title = false;
    broken_count = 0;
    paragraph[0] = '\0';
    if (count > 2 && lines[0] != NULL && lines[1] != NULL && lines[1][0] == '\0' && is_sentence(lines[0]) && text_width(FACE_BODY, lines[0]) <= TEXT_WIDTH)
    {
        snprintf(title, title_size, "%s", lines[0]);
        has_title = true;
        at = 2;
    }
    for (; at < count; at++)
    {
        const char *line = lines[at] != NULL ? lines[at] : "";
        bool is_item = line[0] >= '1' && line[0] <= '9' && line[1] == '.';
        if (line[0] == '\0' && goes_on(paragraph, lines, count, at))
            continue;
        if (line[0] == '\0' || is_item)
        {
            break_paragraph(paragraph);
            paragraph[0] = '\0';
            if (line[0] == '\0')
            {
                if (broken_count > 0 && broken[broken_count - 1][0] != '\0')
                    add_line("", 0);
                continue;
            }
        }
        size_t used = strlen(paragraph);
        snprintf(paragraph + used, sizeof(paragraph) - used, "%s%s", used != 0 ? " " : "", line);
        for (char *c = paragraph; *c != '\0'; c++)
        {
            if (*c == '\n')
                *c = ' ';
        }
    }
    break_paragraph(paragraph);
    while (broken_count > 0 && broken[broken_count - 1][0] == '\0')
        broken_count--;
    return has_title;
}

static void show_window(char *const *lines, int count, const char *const *buttons, int button_count, int chosen, const char *last_line)
{
    if (canvas == NULL)
        return;
    struct colour dark = DARK, shade = rgb(RRC_UI_CHOSEN_SHADE);
    char title[MAX_LENGTH] = "";
    bar_screen.is_up = false;
    bool has_title = break_lines(lines, count, title, sizeof(title));
    int text_rows = 0;
    for (int i = 0; i < broken_count; i++)
        text_rows += broken[i][0] == '\0' ? 12 : 23;
#ifdef RRC_UI_LINES
    /* (the buttons stand under the window, as under the pack's own ones) */
    const int first = 42, under = button_count > 0 ? 72 : last_line != NULL ? 66 : 30, highest = 92, buttons_top = 44;
    const struct colour *edge = &dark;
#else
    const int first = 38, under = button_count > 0 || last_line != NULL ? 66 : 20, highest = 74, buttons_top = 58;
    const struct colour *edge = NULL;
#endif
    int height = first - 4 + (has_title ? 36 : 0) + text_rows + under;
    int top = 240 - height / 2;
    if (top < highest)
        top = highest;

    start_screen();
#ifdef RRC_UI_LINES
    draw_window(WINDOW_WIDTH, top, button_count > 0 ? top + height - buttons_top - 12 : top + height);
#else
    draw_window(WINDOW_WIDTH, top, top + height);
#endif
    int y = top + first;
    if (has_title)
    {
        struct colour title_edge = TITLE_EDGE;
        draw_text_centered(text_width(FACE_ROW, title) <= TEXT_WIDTH ? FACE_ROW : FACE_BODY, ui_width / 2, y, title, rgb(RRC_UI_TITLE), &title_edge);
        y += 36;
    }
    for (int i = 0; i < broken_count; i++)
    {
        if (broken[i][0] == '\0')
        {
            y += 12;
            continue;
        }
        draw_text_centered(FACE_BODY, ui_width / 2, y, broken[i], TEXT, edge);
        y += 23;
    }
    if (last_line != NULL)
        draw_text_centered(FACE_SMALL, ui_width / 2, top + height - 26, last_line, FAINT, edge);
    const float width = 196, gap = 24;
    float x = (ui_width - button_count * width - (button_count - 1) * gap) / 2;
    for (int i = 0; i < button_count; i++)
    {
        struct box_look look = {rgb(60, 63, 80), rgb(36, 37, 50), 256, rgb(126, 130, 150), 2.0f, 0.0f};
        draw_entry_box(x, top + height - buttons_top, width, 40, 10, i == chosen, look);
        draw_text_centered(FACE_BODY, x + width / 2, top + height - buttons_top + 26, buttons[i], ENTRY_TEXT(i == chosen), i == chosen ? &shade : &dark);
        x += width + gap;
    }
    static const struct hint hints[] = {{"A", "OK"}};
    if (button_count > 0)
        draw_hints(hints, 1);
    draw_versions();
    present(0, UI_HEIGHT);
}

void rrc_ui_window(char *const *lines, int count, const char *const *buttons, int button_count, int chosen)
{
    show_window(lines, count, buttons, button_count, chosen, NULL);
}

void rrc_ui_end_with_error(char *const *lines, int count, int seconds)
{
    for (int left = seconds; left > 0; left--)
    {
        char text[64];
        snprintf(text, sizeof(text), "The launcher ends in %d second%s.", left, left == 1 ? "" : "s");
        show_window(lines, count, NULL, 0, 0, text);
        usleep(1000000);
    }
    exit(1);
}

void rrc_ui_fatal(const char *format, ...)
{
    char text[512];
    va_list list;
    va_start(list, format);
    vsnprintf(text, sizeof(text), format, list);
    va_end(list);
    if (canvas == NULL) /* too early for a window: the way it is without one */
    {
        printf("%s", text);
        usleep(RRC_EXIT_DELAY);
        exit(1);
    }
    char *lines[] = {"Something went wrong.", "", text, "", "Start the launcher again. If it happens once more, tell us what is written here."};
    rrc_ui_end_with_error(lines, 5, 15);
}

/* ---------------- the menu ---------------- */

void rrc_ui_menu(const struct rrc_ui_entry *entries, int count, int chosen)
{
    if (canvas == NULL)
        return;
    struct colour dark = DARK, shade = rgb(RRC_UI_CHOSEN_SHADE);
    bar_screen.is_up = false;
    start_screen();
    const float width = 500;
    float left = (ui_width - width) / 2;
#ifdef RRC_UI_LINES
    int y = 112;
#else
    /* four entries or more (the Wii Menu channel's): a little closer together, so that the help still fits under them */
    const bool is_compact = count > 3;
    int y = is_compact ? 84 : 92;
#endif
    for (int i = 0; i < count; i++)
    {
        const struct rrc_ui_entry *entry = &entries[i];
        bool is_chosen = i == chosen;
#ifdef RRC_UI_LINES
        int height = i == 0 ? 54 : 48;
#else
        int height = i == 0 ? (is_compact ? 48 : 54) : (is_compact ? 44 : 48);
#endif
        struct box_look look = {rgb(34, 35, 46), rgb(20, 20, 28), 222, rgb(104, 108, 126), 2.0f, 0.0f};
        draw_entry_box(left, y, width, height, 11, is_chosen, look);
        const struct colour *under = is_chosen ? &shade : &dark;
        struct colour letters = ENTRY_TEXT(is_chosen);
        int baseline = y + height / 2 + 8;
        draw_text(FACE_ROW, left + 22, baseline, entry->label, letters, under);
        if (entry->value != NULL)
        {
#ifdef RRC_UI_LINES
            /* what is chosen stands on a chequered field of its own, between the arrows while the entry is the chosen one */
            float field_width = text_width(FACE_BODY, entry->value) + 32, field_right = left + width - 22 - ARROW_WIDTH - 12;
            if (field_width < 112)
                field_width = 112;
            struct box_look field = {rgb(7, 7, 9), rgb(7, 7, 9), 256, is_chosen ? rgb(150, 150, 160) : rgb(84, 84, 92), 1.0f, 0.0f};
            draw_box(field_right - field_width, y + 10, field_width, height - 20, 0, &field);
            draw_chequers(field_right - field_width + 1, y + 11, field_width - 2, height - 22, 5, rgb(42, 42, 48), 256);
            draw_text_centered(FACE_BODY, field_right - field_width / 2, baseline - 2, entry->value, is_chosen ? WHITE : rgb(RRC_UI_PLAIN_TEXT), &dark);
            if (is_chosen)
            {
                draw_arrow(field_right + 12, y + height / 2, true, letters);
                draw_arrow(field_right - field_width - 12, y + height / 2, false, letters);
            }
#else
            float right = left + width - 22;
            if (is_chosen)
            {
                draw_arrow(right - ARROW_WIDTH, y + height / 2, true, letters);
                right -= ARROW_WIDTH + 12;
            }
            right -= text_width(FACE_BODY, entry->value);
            draw_text(FACE_BODY, right, baseline - 2, entry->value, is_chosen ? letters : TEXT, under);
            if (is_chosen)
                draw_arrow(right - 12, y + height / 2, false, letters);
#endif
        }
#ifdef RRC_UI_LINES
        y += height + 14;
#else
        y += height + (is_compact ? 10 : 14);
#endif
        if (entry->below != NULL)
        {
#ifdef RRC_UI_LINES
            draw_text(FACE_SMALL, left + 24, y + 5, entry->below, FAINT, &dark);
            y += 24;
#else
            draw_text(FACE_SMALL, left + 24, y + 5, entry->below, TEXT, &dark);
            y += is_compact ? 22 : 24;
#endif
        }
    }
    if (entries[chosen].help != NULL)
    {
#ifdef RRC_UI_LINES
        /* at the right above the picture's lower line; all entries' smaller if one of them would reach the higher part of that line */
        const char *help = entries[chosen].help;
        enum face face = FACE_BODY;
        for (int i = 0; i < count; i++)
        {
            if (entries[i].help != NULL && text_width(FACE_BODY, entries[i].help) > ui_width - 30.0f - 262.0f)
                face = FACE_SMALL;
        }
        draw_text(face, ui_width - 30.0f - text_width(face, help), HELP_BASELINE, help, TEXT, &dark);
#else
        struct box_look look = {DARK, DARK, 140, DARK, 0.0f, 0.0f};
        draw_box(left, is_compact ? 352 : 344, width, 36, 9, &look);
        draw_text_centered(FACE_BODY, ui_width / 2, is_compact ? 376 : 368, entries[chosen].help, TEXT, NULL);
#endif
    }
    static const struct hint hints[] = {{"A", "Choose"}, {"HOME", "Exit"}};
    draw_hints(hints, 2);
    draw_versions();
    present(0, UI_HEIGHT);
}

#endif
