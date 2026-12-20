/*
    main.c - the forwarder: a channel's program that starts the launcher from the SD card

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

/*
    What a channel on the Wii Menu runs when it is the launcher's: it reads the launcher's own program from the SD card
    (RRC_PACK_APP_DOL of packs/<pack>.h, the file the Homebrew Channel would start) and starts it in its own place, with its
    path as its first argument, as the Homebrew Channel does. The launcher on the card can then be replaced, by hand or by
    itself, without the channel ever changing.

    It says on the screen what it is doing, from its first moment on: a channel that stops somewhere on a console then shows
    where. Two small marks at the lower left tell the last two steps apart, which can't write any more: the first one is drawn
    when everything is shut down, the second one by the code that has put the launcher in place, right before it jumps to it.

    Nothing here is for one console only, and it needs no access to the hardware's registers. (The first version asked a
    Wii U for its wide picture by two writes to its registers. A channel started from the Wii Menu has the picture the Wii
    Menu had, as the launcher has when the Homebrew Channel starts it: they are gone.)

    Where it is linked matters on a console: see the Makefile (not at 0x81000000).
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <gccore.h>
#include <fat.h>
#include <sdcard/wiisd_io.h>

#define PROGRAM_ADDRESS 0x80A00000 /* the file is read to here: below this program (the Makefile's LINK_ADDRESS), above the one it starts */
#define PROGRAM_MAX 0x200000
#define PROGRAM_LOWEST 0x80003400 /* where homebrew programs begin */
#define PROGRAM_HIGHEST 0x808F0000
#define STUB_ADDRESS 0x80900000

struct dol
{
    u32 offsets[18];
    u32 addresses[18];
    u32 sizes[18];
    u32 bss_address;
    u32 bss_size;
    u32 entry;
};

extern const u8 forwarder_stub[];
extern const u8 forwarder_stub_end[];
typedef void (*stub_function)(void *program, char *line, u32 line_length, u32 *mark, u32 mark_stride);

static GXRModeObj *mode;
static u32 *screen;

static void show_screen(void)
{
    VIDEO_Init();
    mode = VIDEO_GetPreferredMode(NULL);
    screen = MEM_K0_TO_K1(SYS_AllocateFramebuffer(mode));
    VIDEO_ClearFrameBuffer(mode, screen, COLOR_BLACK);
    CON_Init(screen, 40, 60, mode->fbWidth - 40, mode->xfbHeight - 60, mode->fbWidth * VI_DISPLAY_PIX_SZ);
    VIDEO_Configure(mode);
    VIDEO_SetNextFramebuffer(screen);
    VIDEO_SetBlack(false);
    VIDEO_Flush();
    VIDEO_WaitVSync();
    if (mode->viTVMode & VI_NON_INTERLACE)
        VIDEO_WaitVSync();
}

/* Where the n-th mark is on the screen (24 pixels wide, 6 lines high, under the text) */
static u32 *mark_place(int n)
{
    return screen + (mode->xfbHeight - 44) * (mode->fbWidth / 2) + 24 + n * 20;
}

static void draw_mark(int n)
{
    u32 *at = mark_place(n);
    for (int row = 0; row < 6; row++)
    {
        for (int i = 0; i < 12; i++)
            at[row * (mode->fbWidth / 2) + i] = COLOR_WHITE;
    }
}

/* 0: the card can't be used; 1: the launcher's program isn't on it; 2: it is no program. Otherwise it doesn't return. */
static int start_launcher(void)
{
    printf("  SD card ...");
    if (!__io_wiisd.startup() || !__io_wiisd.isInserted() || !fatMountSimple("sd", &__io_wiisd))
        return 0;
    printf(" ok\n");

    struct dol *program = (struct dol *)PROGRAM_ADDRESS;
    printf("  sd:" RRC_PACK_APP_DOL " ...");
    FILE *file = fopen("sd:" RRC_PACK_APP_DOL, "rb");
    if (file == NULL)
        return 1;
    u32 size = fread(program, 1, PROGRAM_MAX, file);
    bool is_whole = fgetc(file) == EOF;
    fclose(file);
    fatUnmount("sd");
    __io_wiisd.shutdown();
    if (!is_whole || size < 0x100)
        return 2;

    bool has_entry = false;
    for (int i = 0; i < 18; i++)
    {
        u32 at = program->offsets[i], to = program->addresses[i], length = program->sizes[i];
        if (length == 0)
            continue;
        if (at < 0x100 || at > size || length > size - at || to < PROGRAM_LOWEST || to > PROGRAM_HIGHEST || length > PROGRAM_HIGHEST - to)
            return 2;
        if (program->entry >= to && program->entry - to < length)
            has_entry = true;
    }
    if (!has_entry)
        return 2;
    printf(" %u bytes\n", (unsigned int)size);

    static const char path[] = "sd:" RRC_PACK_APP_DOL;
    char *line = (char *)program + ((size + 31) & ~31);
    memcpy(line, path, sizeof(path));

    stub_function stub = (stub_function)STUB_ADDRESS;
    u32 stub_size = forwarder_stub_end - forwarder_stub;
    memcpy(stub, forwarder_stub, stub_size);
    DCFlushRange(stub, (stub_size + 31) & ~31);
    ICInvalidateRange(stub, (stub_size + 31) & ~31);
    DCFlushRange(program, ((size + 31) & ~31) + 64);

    /* A program that ends itself goes back to whoever left a way back at this place (the Homebrew Channel does). From a channel
       that is the Wii Menu, which is where such a program goes when nothing is here: so nothing of an earlier program may be. */
    memset((void *)0x80001800, 0, 16);
    DCFlushRange((void *)0x80001800, 32);

    printf("  Starting the launcher ...\n");
    VIDEO_WaitVSync();
    VIDEO_WaitVSync();

    /* (the same steps, in the same order, as the launcher takes before it starts the game: source/loader/loader.c) */
    __IOS_ShutdownSubsystems();
    for (u32 i = 0; i < 32; i++)
        IOS_Close(i);
    IRQ_Disable();
    SYS_ResetSystem(SYS_SHUTDOWN, 0, 0);
    draw_mark(0);
    stub(program, line, sizeof(path), mark_place(1), mode->fbWidth * VI_DISPLAY_PIX_SZ);
    return 2;
}

int main(void)
{
    show_screen();
    printf("\n\n  " RRC_PACK_LAUNCHER_NAME " channel\n\n");
    printf("  System software: IOS %d, version %d\n", (int)IOS_GetVersion(), (int)IOS_GetRevision());

    int reached = start_launcher();

    // It didn't start: say why, and back to the Wii Menu
    printf("\n\n");
    if (reached == 0)
        printf("  No SD card that can be read is in the console.\n");
    else if (reached == 1)
        printf("  The launcher is not on the SD card.\n\n  Put the pack's zip on the card: it has the launcher in it.\n");
    else
        printf("  The launcher's file on the SD card is damaged.\n\n  Put the pack's zip on the card again.\n");
    printf("\n  Back to the Wii Menu in a moment...\n");
    for (int i = 0; i < 480; i++)
        VIDEO_WaitVSync();
    SYS_ResetSystem(SYS_RETURNTOMENU, 0, 0);
    return 0;
}
