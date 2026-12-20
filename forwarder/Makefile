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
# In a WAD a small loader runs in front of this program and puts it in place. Both loaders in use sit low in memory (one where
# homebrew programs usually begin, one at 0x80804000), so the program they load is linked high, as channel forwarders are.
LDFLAGS := -g $(MACHDEP) -L$(LIBOGC_LIB) -Wl,-Map,$(BUILD)/forwarder.map,--section-start,.init=0x81000000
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
