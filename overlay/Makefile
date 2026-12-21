.SUFFIXES:
DEVKITPRO ?= /opt/devkitpro
TOPDIR ?= $(CURDIR)
SWITCH2 := 1
export SWITCH2
include $(DEVKITPRO)/libounce/switch2_rules
export CPPFLAGS := -I$(TOPDIR)/../third_party/kaihen/libkaihen/include $(CPPFLAGS)
APP_TITLE := DockPerf
APP_AUTHOR := Zaarour
APP_VERSION := 3.3.2
TARGET := DockPerf
BUILD := build
NO_ICON := 1
ULTRA_SIGNATURE := ULTR2
SOURCES := source lib/libultrahand/common lib/libultrahand/libultra/source lib/libultrahand/libtesla/source
INCLUDES := source ../ui/source ../ui/assets ../common lib/libultrahand/common lib/libultrahand/libultra/include lib/libultrahand/libtesla/include
EXCLUDE_SOURCES := module_funcs.cpp ams_bpc.c payload.cpp reboot_to_payload.c rtc_r2p.cpp util.cpp
ARCH := $(SWITCH2_CPU) -mtp=soft -fPIE
CFLAGS := -Os -Wall -ffunction-sections -fdata-sections -flto -fno-strict-aliasing $(ARCH) $(INCLUDE) -D__SWITCH__ -D__SWITCH2__ -DULTRAHAND_OUNCE_BACKEND=1 -DULTRAHAND_NO_CURL=1 -DUSE_EXCEPTION_WRAP=1 -DAPP_VERSION=\"$(APP_VERSION)\"
CFLAGS += -I$(TOPDIR)/../third_party/kaihen/libkaihen/include
CXXFLAGS := $(CFLAGS) -std=gnu++23 -Wno-dangling-else -fno-exceptions -fno-rtti
ASFLAGS := $(ARCH)
LDFLAGS = -specs=$(LIBNX)/switch.specs $(ARCH) -Wl,-wrap,__cxa_throw -Wl,-wrap,_Unwind_Resume -Wl,-wrap,__gxx_personality_v0 -Wl,--gc-sections
LIBS := -lz -lminizip -lounce_core -lm
LIBDIRS := $(PORTLIBS) $(LIBNX)
include $(TOPDIR)/lib/libultrahand/ultrahand_overlay.mk
