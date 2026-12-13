# SPDX-License-Identifier: GPL-2.0-only
#---------------------------------------------------------------------------------
# gippad: a wired GameSir G7 SE (Xbox One / GIP protocol) as a PS3 controller,
# as a VSH plugin for HEN/CFW.  `make' builds:
#   gippad.sprx    the signed, padded module: the file to load
#   gippad.prx     the module before signing
#
# Shape: PSL1GHT's templates/vsh-plugin (PRX.md, "VSH plugins"), plus one
# addition.  The plugin calls two of the XMB's libraries that the toolchain does
# not ship stubs for under Sony's names: cellUsbd (libusbd.sprx) and sys_io (the
# pad library).  Each gets an import record built the way PSL1GHT builds libvsh
# (ppu/sprx/libvsh/Makefile): a directory stub/<lib>/ with <lib>.nids, the
# function names one per line, and config.h, the library's import-record header.
# `prxgen nids' computes Sony's NIDs from the names (tools/prxgen/nid.c) and the
# result is assembled with PSL1GHT's stub sources, $(PRX_STUB_SRC)/exports.S and
# libexport.c (ppu/sprx/common/).  A misspelled name fails to link, never on
# the console.
#---------------------------------------------------------------------------------
.SUFFIXES:
#---------------------------------------------------------------------------------
ifeq ($(strip $(PSL1GHT)),)
$(error "Please set PSL1GHT in your environment. export PSL1GHT=<path>")
endif

include $(PSL1GHT)/ppu_rules

#---------------------------------------------------------------------------------
# TARGET is the name of the output
# BUILD is the directory where object files & intermediate files will be placed
# SOURCES is a list of directories containing source code
# INCLUDES is a list of directories containing extra header files
# STUBLIBS are the import-stub libraries built from stub/<lib>/<lib>.nids
#---------------------------------------------------------------------------------
TARGET		:=	gippad
BUILD		:=	build
SOURCES		:=	src
INCLUDES	:=	src
STUBLIBS	:=	cellUsbd sys_io

#---------------------------------------------------------------------------------
# options for code generation
#---------------------------------------------------------------------------------
CFLAGS		=	-O2 -Wall -Wextra -mcpu=cell $(MACHDEP) $(INCLUDE)
CXXFLAGS	=	$(CFLAGS)
ASFLAGS		=	$(MACHDEP) $(INCLUDE)

# -nostdlib: no newlib, no libgcc unless listed in LIBS, no start files.  The
# plugin uses the XMB's own C library and heap through libvsh (PRX.md).
LDFLAGS		=	$(MACHDEP) -nostdlib -Wl,-Map,$(notdir $@).map

#---------------------------------------------------------------------------------
# libraries: lv2 syscalls (threads, mutex, files, time), then the XMB's exports
# (stdc, allocator, vshtask_notify), then libgcc for compiler helpers.  The
# import-stub archive is linked by path (see $(OUTPUT).prx below), not by -l.
#---------------------------------------------------------------------------------
LIBS		:=	-llv2 -lvsh -lgcc

# HEN/Cobra load a VSH plugin only if the file is at least as long as its SCE
# header says (header + ELF size); a signed module is shorter, so pad it.
SPRX_FLAGS	:=	--pad

LIBDIRS		:=

#---------------------------------------------------------------------------------
# no real need to edit anything past this point
#---------------------------------------------------------------------------------
ifneq ($(BUILD),$(notdir $(CURDIR)))
#---------------------------------------------------------------------------------

# The build recurses into $(BUILD), where CURDIR is the build directory; the
# stub rules below need the project root, so export it from here.
export TOPDIR	:=	$(CURDIR)
export OUTPUT	:=	$(CURDIR)/$(TARGET)
export VPATH	:=	$(foreach dir,$(SOURCES),$(CURDIR)/$(dir))
export DEPSDIR	:=	$(CURDIR)/$(BUILD)
export BUILDDIR	:=	$(CURDIR)/$(BUILD)

CFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES	:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
sFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
SFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.S)))

ifeq ($(strip $(CPPFILES)),)
	export LD	:=	$(CC)
else
	export LD	:=	$(CXX)
endif

export OFILES	:=	$(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(sFILES:.s=.o) $(SFILES:.S=.o)

export INCLUDE	:=	$(foreach dir,$(INCLUDES), -I$(CURDIR)/$(dir)) \
					$(foreach dir,$(LIBDIRS),-I$(dir)/include) \
					$(LIBPSL1GHT_INC) \
					-I$(CURDIR)/$(BUILD)

export LIBPATHS	:=	$(foreach dir,$(LIBDIRS),-L$(dir)/lib) \
					$(LIBPSL1GHT_LIB)

.PHONY: $(BUILD) clean

#---------------------------------------------------------------------------------
$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

#---------------------------------------------------------------------------------
clean:
	@echo clean ...
	@rm -fr $(BUILD) $(OUTPUT).prx $(OUTPUT).prx.elf $(OUTPUT).sprx

#---------------------------------------------------------------------------------
else

DEPENDS		:=	$(OFILES:.o=.d)

STUBDIR		:=	$(BUILDDIR)/stub
STUBLIB		:=	$(STUBDIR)/libgippadstub.a
STUBOBJS	:=	$(foreach l,$(STUBLIBS),$(STUBDIR)/$(l).o)

#---------------------------------------------------------------------------------
# main targets
#---------------------------------------------------------------------------------
all: $(OUTPUT).sprx

# ppu_rules' %.prx recipe links $^, so listing the stub archive here makes it
# both a build dependency and a link input (gcc treats a .a on the command line
# as an archive: only the members our code references are pulled in).
$(OUTPUT).prx: $(OFILES) $(STUBLIB)

$(STUBLIB): $(STUBOBJS)
	$(VERB) echo stub library ... $(notdir $@)
	$(VERB) rm -f $@
	$(VERB) $(AR) -rc $@ $^

#---------------------------------------------------------------------------------
# One relocatable object per import library, exactly ppu/sprx/libvsh/Makefile's
# recipe: exports.h from the .nids list with `prxgen nids'; the call stubs
# (exports.S) assembled against it; the import record (libexport.c) compiled
# 32-bit and without optimisation like PSL1GHT's other stub libraries; the two
# merged with ld -r.  Both -iquote directories are needed because exports.h is
# generated into the build tree while config.h lives in stub/<lib>/.
#
# Written as a macro expanded per library rather than a pattern rule: the .nids
# file carries the library name twice in its path (stub/<lib>/<lib>.nids).
#---------------------------------------------------------------------------------
define STUB_RULES
$(STUBDIR)/$(1)/exports.h: $(TOPDIR)/stub/$(1)/$(1).nids
	$(VERB) echo nids ... $(1)
	$(VERB) mkdir -p $(STUBDIR)/$(1)
	$(VERB) $(PRXGEN) nids $$< -o $$@

$(STUBDIR)/$(1).o: $(STUBDIR)/$(1)/exports.h $(TOPDIR)/stub/$(1)/config.h $(PRX_STUB_SRC)/exports.S $(PRX_STUB_SRC)/libexport.c
	$(VERB) echo stub ... $(1)
	$(VERB) $(CC) $(MACHDEP) -mregnames -mcpu=cell -D__ASSEMBLY__ -Wa,-mcell -iquote $(STUBDIR)/$(1) -iquote $(TOPDIR)/stub/$(1) $(LIBPSL1GHT_INC) -c $(PRX_STUB_SRC)/exports.S -o $(STUBDIR)/$(1)-exports.o
	$(VERB) $(CC) -w -iquote $(STUBDIR)/$(1) -iquote $(TOPDIR)/stub/$(1) $(LIBPSL1GHT_INC) -S -m32 $(PRX_STUB_SRC)/libexport.c -o $(STUBDIR)/$(1)-libexport.s
	$(VERB) $(CC) -c $(STUBDIR)/$(1)-libexport.s -o $(STUBDIR)/$(1)-libexport.o
	$(VERB) $(PREFIX)ld -r $(STUBDIR)/$(1)-exports.o $(STUBDIR)/$(1)-libexport.o -o $$@
endef

$(foreach l,$(STUBLIBS),$(eval $(call STUB_RULES,$(l))))

-include $(DEPENDS)

#---------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------
