# SPDX-License-Identifier: GPL-2.0-only
# DockPerf's in-game module, build/subsdk: it replaces kaiHEN's attach module at
# sdmc:/kaihen/bin/attach/subsdk. Built as kaiHEN's attach is. Run from the repository root:
#   make -C hook DEVKITPRO=/opt/devkitpro
DEVKITPRO ?= /opt/devkitpro
LIBOUNCE ?= $(DEVKITPRO)/libounce
KAIHEN_INCLUDE ?= ../third_party/kaihen/libkaihen/include
include $(LIBOUNCE)/switch2_cpu.mk
PREFIX := $(DEVKITPRO)/devkitA64/bin/aarch64-none-elf-
OUT := build
ATTACH := kaihen/attach
ARCH := $(SWITCH2_CPU) -mtp=soft -fPIC -ffixed-x18
CFLAGS := $(ARCH) -std=gnu11 -O2 -Wall -Wextra -Werror -fvisibility=hidden \
    -ffunction-sections -fdata-sections -fno-stack-protector -MMD -MP \
    -DKAIHEN_ATTACH_FPS=1 -I$(ATTACH)/source \
    -D__SWITCH__ -D__SWITCH2__ -I../common -I$(KAIHEN_INCLUDE) -I$(LIBOUNCE)/include

all: $(OUT)/subsdk

$(OUT):
	mkdir -p $@

$(OUT)/%.o: source/%.c | $(OUT)
	$(PREFIX)gcc $(CFLAGS) -c $< -o $@

$(OUT)/fps.o: $(ATTACH)/source/fps.c | $(OUT)
	$(PREFIX)gcc $(CFLAGS) -c $< -o $@

$(OUT)/crt0.o: $(ATTACH)/source/crt0.s | $(OUT)
	$(PREFIX)gcc $(ARCH) -c $< -o $@

# A shared object without startup files. rtld relocates it, binds its imports from the game's
# SDK and runs the combined initializer. Keep kaihenBlocks first in the data segment.
OBJECTS := $(OUT)/crt0.o $(OUT)/combined.o $(OUT)/hook.o $(OUT)/fps.o
$(OUT)/hook.elf: $(OBJECTS) $(ATTACH)/attach.ld
	$(PREFIX)gcc $(ARCH) -nostartfiles -shared -Wl,-T,$(ATTACH)/attach.ld -Wl,--gc-sections \
	    -Wl,-z,text -Wl,--build-id=sha1 -Wl,--hash-style=sysv -Wl,-init=dockperfFpsInit \
	    -Wl,-Bsymbolic -Wl,--exclude-libs=ALL \
	    $(OBJECTS) -L$(LIBOUNCE)/lib -lounce_core -lc -lgcc -o $@

$(OUT)/subsdk: $(OUT)/hook.elf
	$(DEVKITPRO)/tools/bin/elf2nso $< $@

clean:
	rm -rf $(OUT)

-include $(OUT)/*.d

.PHONY: all clean
