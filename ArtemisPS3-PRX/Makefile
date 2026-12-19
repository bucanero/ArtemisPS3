# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Damián Parrino (bucanero)
#---------------------------------------------------------------------------------
# Artemis PS3 PRX (VSH plugin), PSL1GHT build.  `make' builds
#   out/artemis_ps3.sprx   the signed, padded plugin the GUI loads into the XMB
#   out/artemis_ps3.prx    the module before signing
#   agent/out/artemis_trophy.sprx  the trophy agent (agent/), which the plugin
#                          loads into the running game for the Trophies screen
# (in out/: artemis_ps3.sprx/.prx next to this Makefile are the original
# r5 binaries, kept in git)
# Needs a PSL1GHT with PRX support (prxgen, lv2-prx.ld, libvsh) and
# ps3mapi-lib installed in portlibs.  The Cell SDK build is Makefile.cellsdk.
# `make test' builds and runs the code engine's tests on this computer.
#---------------------------------------------------------------------------------
.SUFFIXES:
ifeq ($(strip $(PSL1GHT)),)
$(error "Please set PSL1GHT in your environment. export PSL1GHT=<path>")
endif

include $(PSL1GHT)/ppu_rules

TARGET		:=	artemis_ps3
BUILD		:=	build
SOURCES		:=	source
INCLUDES	:=	source

# -O2, not -Os: GCC 13 (PSL1GHT's) crashes on -Os here (an internal compiler
# error in the PowerPC out-of-line register save/restore routines).
CFLAGS		=	-O2 -Wall -mcpu=cell $(MACHDEP) $(INCLUDE) -I$(PORTLIBS)/include
CXXFLAGS	=	$(CFLAGS)
ASFLAGS		=	$(MACHDEP) $(INCLUDE)

# -nostdlib: no newlib, no libgcc unless listed in LIBS, no start files.
# --gc-sections: drop the parts of ps3mapi-lib (and our own code) that are
# never called; VSH memory is small.
LDFLAGS		=	$(MACHDEP) -nostdlib -Wl,--gc-sections -Wl,-Map,$(notdir $@).map

# ps3mapi-lib (process memory), pads (the XMB's sys_io), lv2 calls, the XMB's
# exports (libvsh: stdc, allocator, vshmain, vshtask), then libgcc
LIBS		:=	-L$(PORTLIBS)/lib -lps3mapi -lio -llv2 -lvsh -lgcc

# HEN/Cobra load a VSH plugin only if the file is at least as long as its SCE
# header says (header + ELF size); a signed module is shorter, so pad it.
SPRX_FLAGS	:=	--pad

ifneq ($(BUILD),$(notdir $(CURDIR)))

export OUTPUT	:=	$(CURDIR)/out/$(TARGET)
export PLUGINDIR	:=	$(CURDIR)
export VPATH	:=	$(foreach dir,$(SOURCES),$(CURDIR)/$(dir))
export DEPSDIR	:=	$(CURDIR)/$(BUILD)
export BUILDDIR	:=	$(CURDIR)/$(BUILD)

CFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
SFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.S)))

export LD	:=	$(CC)

export OFILES	:=	$(CFILES:.c=.o) $(SFILES:.S=.o)

export INCLUDE	:=	$(foreach dir,$(INCLUDES), -I$(CURDIR)/$(dir)) \
					$(LIBPSL1GHT_INC) \
					-I$(CURDIR)/$(BUILD)

export LIBPATHS	:=	$(LIBPSL1GHT_LIB)

.PHONY: $(BUILD) clean test

$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@[ -d out ] || mkdir -p out
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile
	@$(MAKE) --no-print-directory -C agent

test:
	@$(MAKE) --no-print-directory -C tests

clean:
	@echo clean ...
	@rm -fr $(BUILD) $(OUTPUT).prx $(OUTPUT).prx.elf $(OUTPUT).sprx
	@$(MAKE) --no-print-directory -C agent clean

else

DEPENDS	:=	$(OFILES:.o=.d)

all: $(OUTPUT).sprx

$(OUTPUT).prx: $(OFILES) paf.o vshcommon.o

# Import stubs for the XMB's paf functions (paf/exports.h), built like
# PSL1GHT's libvsh: the stubs and the import record, linked into one object.
# The plugin imports paf only from these, never from libvsh's paf.
STUB_SRC	:=	$(PSL1GHT)/ppu/share/prx-stub

paf.o: $(PLUGINDIR)/paf/exports.h $(PLUGINDIR)/paf/config.h
	@echo paf stubs
	@$(CC) $(MACHDEP) -mregnames -mcpu=cell -D__ASSEMBLY__ -Wa,-mcell -iquote $(PLUGINDIR)/paf \
		$(LIBPSL1GHT_INC) -c $(STUB_SRC)/exports.S -o paf-exports.o
	@$(CC) -w -iquote $(PLUGINDIR)/paf $(LIBPSL1GHT_INC) -S -m32 $(STUB_SRC)/libexport.c -o paf-libexport.s
	@$(CC) -c paf-libexport.s -o paf-libexport.o
	@$(PREFIX)ld -r paf-exports.o paf-libexport.o -o $@

# vshcommon (vshcommon/exports.h): the notification with an icon, only used
# with -DXMBUI_NOTIFY_ICON (else --gc-sections drops it, import record
# included).  Not in PSL1GHT's libvsh; built the same way.
vshcommon.o: $(PLUGINDIR)/vshcommon/exports.h $(PLUGINDIR)/vshcommon/config.h
	@echo vshcommon stubs
	@$(CC) $(MACHDEP) -mregnames -mcpu=cell -D__ASSEMBLY__ -Wa,-mcell -iquote $(PLUGINDIR)/vshcommon \
		$(LIBPSL1GHT_INC) -c $(STUB_SRC)/exports.S -o vshcommon-exports.o
	@$(CC) -w -iquote $(PLUGINDIR)/vshcommon $(LIBPSL1GHT_INC) -S -m32 $(STUB_SRC)/libexport.c -o vshcommon-libexport.s
	@$(CC) -c vshcommon-libexport.s -o vshcommon-libexport.o
	@$(PREFIX)ld -r vshcommon-exports.o vshcommon-libexport.o -o $@

-include $(DEPENDS)

endif
