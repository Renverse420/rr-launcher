# The forwarder: the program of a channel (a WAD's), which does nothing but start the launcher from the SD card
# (the pack's RRC_PACK_APP_DOL, sd:/apps/<launcher>/boot.dol). The channel then never has to change when the launcher does.
#   make PACK=luminous     ->  forwarder-luminous.dol
ifeq ($(strip $(DEVKITPPC)),)
$(error "Please set DEVKITPPC in your environment. export DEVKITPPC=<path to>devkitPPC")
endif
include $(DEVKITPPC)/wii_rules

PACK ?= luminous
BUILD := build-$(PACK)
CFLAGS := -include ../packs/$(PACK).h -O2 -Wall $(MACHDEP) -I$(LIBOGC_INC) -I../shared
# It is linked high, as channel forwarders are: it reads the launcher, which is linked where homebrew programs usually begin, to
# its place while it runs itself, and a loader in front of it in a WAD sits low in memory too.
#
# NOT at 0x81000000, where such programs often are. libogc's start-up (SYS_Init) puts the sound processor's boot code at
# 0x81000000 for a moment, 128 bytes, and then the old bytes back, without writing them through the processor's data cache to
# memory. libogc 3's start code returns from SYS_Init to its own next instructions; linked at 0x81000000 those are at
# 0x81000078, where memory still holds the sound processor's code: the program stops there, before main, on a black screen.
# Dolphin shows exactly that with "AccurateCPUCache = True" (and not without: it then has no data cache at all), and it fits
# what the first channel did on a console (2026-12-20): black from the moment it was started. Linked as it is now, the
# channel works on that console. An older libogc's start code never came back from SYS_Init, so a program built with it
# can be there.
LINK_ADDRESS := 0x81100000
LDFLAGS := -g $(MACHDEP) -L$(LIBOGC_LIB) -Wl,-Map,$(BUILD)/forwarder.map,--section-start,.init=$(LINK_ADDRESS)
LIBS := -lfat -logc -lm
OFILES := $(BUILD)/main.o $(BUILD)/stub.o

.PHONY: all clean
all: forwarder-$(PACK).dol

$(BUILD):
	@mkdir -p $@
$(BUILD)/%.o: source/%.c ../packs/$(PACK).h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD)/%.o: source/%.S | $(BUILD)
	$(CC) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
forwarder-$(PACK).elf: $(OFILES)
	$(CC) $(OFILES) $(LDFLAGS) $(LIBS) -o $@
forwarder-$(PACK).dol: forwarder-$(PACK).elf
	elf2dol $< $@
clean:
	@rm -fr $(BUILD) forwarder-$(PACK).elf forwarder-$(PACK).dol
