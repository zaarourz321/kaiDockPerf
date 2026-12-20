# DockPerf's backend plugin, build/dockperf.nso. Run from the repository root:
#   make -C backend DEVKITPRO=/opt/devkitpro
.DEFAULT_GOAL := all

DEVKITPRO ?= /opt/devkitpro
DEVKITA64 ?= $(DEVKITPRO)/devkitA64
CPU_MK := $(DEVKITPRO)/libounce/switch2_cpu.mk
ifeq ($(wildcard $(CPU_MK)),)
$(error Missing $(CPU_MK). Set DEVKITPRO to an ounce-devkit installation)
endif
include $(CPU_MK)

# Build and link the local kaiHEN runtime explicitly, including cooperative stop.
KAIHEN_ROOT ?= ../third_party/kaihen/libkaihen
KAIHEN_INCLUDE ?= $(KAIHEN_ROOT)/include

TARGET := dockperf
BUILD := build
SOURCES := main settings core device store capture capture_device clock_policy clock_device
SOURCE_DIR := rewrite
CC := $(DEVKITA64)/bin/aarch64-none-elf-gcc
ELF2NSO := $(DEVKITPRO)/tools/bin/elf2nso
ARCH := $(SWITCH2_CPU) -mtp=soft -fPIE
CPPFLAGS += -D__SWITCH__ -D__SWITCH2__ -I../common -I$(KAIHEN_INCLUDE) \
    -I$(DEVKITPRO)/portlibs/switch2/include -I$(DEVKITPRO)/libounce/include
CFLAGS += $(ARCH) -std=gnu11 -O2 -Wall -Wextra -Wformat=2 -Werror \
    -ffunction-sections -fdata-sections -MMD -MP
LDFLAGS += $(ARCH) -specs=$(DEVKITPRO)/libounce/switch.specs -Wl,--gc-sections,-Map,$(BUILD)/dockperf.map
LDLIBS += $(KAIHEN_ROOT)/build/libkaihen_plugin.a \
    -L$(DEVKITPRO)/portlibs/switch2/lib -L$(DEVKITPRO)/libounce/lib -lounce_core

OBJECTS := $(SOURCES:%=$(BUILD)/%.o)

all: $(BUILD)/$(TARGET).nso

runtime:
	$(MAKE) -C $(KAIHEN_ROOT) all DEVKITPRO=$(DEVKITPRO)

$(KAIHEN_ROOT)/build/libkaihen_plugin.a: runtime
	@test -f $@

$(BUILD):
	mkdir -p $@

$(BUILD)/%.o: $(SOURCE_DIR)/%.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/$(TARGET).elf: $(OBJECTS) $(KAIHEN_ROOT)/build/libkaihen_plugin.a
	$(CC) $(LDFLAGS) $(OBJECTS) $(LDLIBS) -o $@

$(BUILD)/$(TARGET).nso: $(BUILD)/$(TARGET).elf
	$(ELF2NSO) $< $@

clean:
	rm -rf $(BUILD)

-include $(OBJECTS:.o=.d)
.PHONY: all clean runtime
