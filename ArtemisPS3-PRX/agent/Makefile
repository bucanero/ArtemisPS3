# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Damián Parrino (bucanero)
#---------------------------------------------------------------------------------
# Artemis trophy agent (TROPHY-MENU.md), PSL1GHT build.  `make' builds
#   out/artemis_trophy.sprx   the module the plugin loads into the running game
# Runs in the game's process: lv2 syscalls, sysPrxForUser and sceNpTrophy
# only (no libc).  Needs a PSL1GHT with libsystrophy, sysutil/trophy.h and
# make_sprx --game (the ps3dev nightly of 2026-12-18 or later).
#---------------------------------------------------------------------------------
.SUFFIXES:
ifeq ($(strip $(PSL1GHT)),)
$(error "Please set PSL1GHT in your environment. export PSL1GHT=<path>")
endif

include $(PSL1GHT)/ppu_rules

TARGET		:=	artemis_trophy
BUILD		:=	build
SOURCES		:=	source
INCLUDES	:=	source ../source

CFLAGS		=	-O2 -Wall -mcpu=cell -ffreestanding $(MACHDEP) $(INCLUDE)
ASFLAGS		=	$(MACHDEP) $(INCLUDE)
LDFLAGS		=	$(MACHDEP) -nostdlib -Wl,--gc-sections -Wl,-Map,$(notdir $@).map
LIBS		:=	-lsystrophy -llv2 -lgcc

# Signed as a game module (--game: game auth ID 0x1010000001000003,
# application capabilities), not as a VSH module (make_sprx's default, the
# XMB's auth ID): PS3HEN hangs loading a VSH-signed module into a game.
SPRX_FLAGS	:=	--pad --game

ifneq ($(BUILD),$(notdir $(CURDIR)))

export OUTPUT	:=	$(CURDIR)/out/$(TARGET)
export VPATH	:=	$(foreach dir,$(SOURCES),$(CURDIR)/$(dir))
export DEPSDIR	:=	$(CURDIR)/$(BUILD)
export BUILDDIR	:=	$(CURDIR)/$(BUILD)

CFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))

export LD	:=	$(CC)
export OFILES	:=	$(CFILES:.c=.o)
export INCLUDE	:=	$(foreach dir,$(INCLUDES), -I$(CURDIR)/$(dir)) \
					$(LIBPSL1GHT_INC) \
					-I$(CURDIR)/$(BUILD)
export LIBPATHS	:=	$(LIBPSL1GHT_LIB)

.PHONY: $(BUILD) clean

$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@[ -d out ] || mkdir -p out
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

clean:
	@echo clean ...
	@rm -fr $(BUILD) out

else

DEPENDS	:=	$(OFILES:.o=.d)

all: $(OUTPUT).sprx

$(OUTPUT).prx: $(OFILES)

-include $(DEPENDS)

endif
