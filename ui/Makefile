# DockPerf's frontend, dockperf-ui.nro: a graphical app started from hbmenu. It carries the
# in-game module (../hook/build/subsdk), so build the hook first. Run from the repository root:
#   make -C hook DEVKITPRO=/opt/devkitpro
#   make -C ui DEVKITPRO=/opt/devkitpro
DEVKITPRO ?= /opt/devkitpro
LIBOUNCE ?= $(DEVKITPRO)/libounce
KAIHEN_INCLUDE ?= ../third_party/kaihen/libkaihen/include
include $(LIBOUNCE)/switch2_cpu.mk
PREFIX := $(DEVKITPRO)/devkitA64/bin/aarch64-none-elf-
TARGET := dockperf-ui
OUT := build
VERSION ?= 3.2.6
MODULE := ../hook/build/subsdk
ARCH := $(SWITCH2_CPU) -mtp=soft -fPIE
CFLAGS := $(ARCH) -std=gnu11 -O2 -Wall -Wextra -Werror -ffunction-sections -fdata-sections -MMD -MP \
    -D__SWITCH__ -D__SWITCH2__ -I../common -I$(KAIHEN_INCLUDE) -I$(LIBOUNCE)/include
LDFLAGS := $(ARCH) -specs=$(LIBOUNCE)/switch.specs -Wl,--gc-sections
LIBS := -L$(LIBOUNCE)/lib -lnx -lm

OBJS := $(OUT)/main.o $(OUT)/client.o $(OUT)/games.o $(OUT)/kaihen_ini.o $(OUT)/module.o \
    $(OUT)/rates.o $(OUT)/installed.o $(OUT)/settings.o $(OUT)/seen.o $(OUT)/module_blob.o

all: $(OUT)/$(TARGET).nro

$(OUT)/main.o: assets/NotoSans-Regular.ttf

$(OUT):
	mkdir -p $@

$(OUT)/%.o: source/%.c | $(OUT)
	$(PREFIX)gcc $(CFLAGS) -c $< -o $@

$(OUT)/%.o: ../backend/source/%.c | $(OUT)
	$(PREFIX)gcc $(CFLAGS) -c $< -o $@

$(OUT)/settings.o: ../backend/rewrite/settings.c | $(OUT)
	$(PREFIX)gcc $(CFLAGS) -c $< -o $@

$(OUT)/module_blob.o: source/module_blob.s $(MODULE) | $(OUT)
	$(PREFIX)gcc $(ARCH) -Wa,-I$(dir $(MODULE)) -c $< -o $@

$(MODULE):
	$(error Build the module first: make -C hook)

$(OUT)/$(TARGET).elf: $(OBJS)
	$(PREFIX)gcc $(LDFLAGS) $^ $(LIBS) -o $@

$(OUT)/$(TARGET).nacp: Makefile | $(OUT)
	$(DEVKITPRO)/tools/bin/nacptool --create "DockPerf" "kaiDockPerf" "$(VERSION)" $@

$(OUT)/$(TARGET).nro: $(OUT)/$(TARGET).elf $(OUT)/$(TARGET).nacp assets/icon.jpg
	$(DEVKITPRO)/tools/bin/elf2nro $< $@ --icon=assets/icon.jpg --nacp=$(OUT)/$(TARGET).nacp

clean:
	rm -rf $(OUT)

-include $(OUT)/*.d

.PHONY: all clean
