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

    On a Wii U the Wii's picture is 4:3 unless somebody asks for more: with the console set to 16:9, this does (it can only
    if the channel was given access to the hardware's registers; without that the two writes do nothing).
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <gccore.h>
#include <fat.h>
#include <sdcard/wiisd_io.h>
#include <ogc/machine/processor.h>

#define PROGRAM_ADDRESS 0x80A00000 /* the file is read to here: below this program (linked at 0x81000000), above the one it becomes */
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
typedef void (*stub_function)(void *program, char *line, u32 line_length);

static bool is_wii_u(void)
{
    return *(vu16 *)0xCD8005A0 == 0xCAFE;
}

/* 0: the card can't be used; 1: the launcher's program isn't on it; 2: it is no program. Otherwise it doesn't return. */
static int start_launcher(void)
{
    if (!__io_wiisd.startup() || !__io_wiisd.isInserted() || !fatMountSimple("sd", &__io_wiisd))
        return 0;

    struct dol *program = (struct dol *)PROGRAM_ADDRESS;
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

    static const char path[] = "sd:" RRC_PACK_APP_DOL;
    char *line = (char *)program + ((size + 31) & ~31);
    memcpy(line, path, sizeof(path));

    stub_function stub = (stub_function)STUB_ADDRESS;
    u32 stub_size = forwarder_stub_end - forwarder_stub;
    memcpy(stub, forwarder_stub, stub_size);
    DCFlushRange(stub, (stub_size + 31) & ~31);
    ICInvalidateRange(stub, (stub_size + 31) & ~31);
    DCFlushRange(program, ((size + 31) & ~31) + 64);

    __IOS_ShutdownSubsystems();
    for (u32 i = 0; i < 32; i++)
        IOS_Close(i);
    IRQ_Disable();
    SYS_ResetSystem(SYS_SHUTDOWN, 0, 0);
    stub(program, line, sizeof(path));
    return 2;
}

int main(void)
{
    if (is_wii_u() && CONF_GetAspectRatio() == CONF_ASPECT_16_9)
    {
        write32(0x0D8006A0, 0x30000004);
        mask32(0x0D8006A8, 0, 2);
    }

    int reached = start_launcher();

    // It didn't start: say why, and back to the Wii Menu
    VIDEO_Init();
    GXRModeObj *mode = VIDEO_GetPreferredMode(NULL);
    void *screen = MEM_K0_TO_K1(SYS_AllocateFramebuffer(mode));
    VIDEO_ClearFrameBuffer(mode, screen, COLOR_BLACK);
    CON_Init(screen, 40, 60, mode->fbWidth - 40, mode->xfbHeight - 60, mode->fbWidth * VI_DISPLAY_PIX_SZ);
    VIDEO_Configure(mode);
    VIDEO_SetNextFramebuffer(screen);
    VIDEO_SetBlack(false);
    VIDEO_Flush();
    VIDEO_WaitVSync();
    if (mode->viTVMode & VI_NON_INTERLACE)
        VIDEO_WaitVSync();

    printf("\n\n  " RRC_PACK_LAUNCHER_NAME "\n\n");
    if (reached == 0)
        printf("  No SD card that can be read is in the console.\n");
    else if (reached == 1)
        printf("  The launcher is not on the SD card:\n  sd:" RRC_PACK_APP_DOL "\n\n  Put the pack's zip on the card: it has the launcher in it.\n");
    else
        printf("  The launcher's file on the SD card is damaged:\n  sd:" RRC_PACK_APP_DOL "\n\n  Put the pack's zip on the card again.\n");
    printf("\n  Back to the Wii Menu in a moment...\n");
    for (int i = 0; i < 480; i++)
        VIDEO_WaitVSync();
    SYS_ResetSystem(SYS_RETURNTOMENU, 0, 0);
    return 0;
}
