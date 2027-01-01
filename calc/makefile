NAME = ARMACCEL
DESCRIPTION = "ARMAccel firmware manager"
COMPRESSED = YES
ARCHIVED = YES
HAS_PRINTF = NO
APP_TOOLS ?= ../../CE_app_tools

CFLAGS = -Wall -Wextra -Oz -I../lib -I$(APP_TOOLS)/src $(EXTRA)
LTOFLAGS = $(filter-out -I%,$(CFLAGS))
# image.c provides the bounded ZX7 decoder.
EXTRA_CSOURCES = ../lib/jobs.c ../lib/power.c ../lib/protocol.c ../lib/routines.c ../lib/spi.c $(APP_TOOLS)/src/image.c
EXTRA_USERHEADERS = $(wildcard ../lib/*.h) $(APP_TOOLS)/src/appinst.h ../fw/build/peek.h
LIBLOAD_LIBS = $(filter-out %/ARMACCEL.lib,$(wildcard $(shell cedev-config --prefix)/lib/libload/*.lib))
EXTRA_LDFLAGS += --no-warn-execstack
EXTRA_PRE_LDFLAGS += --no-warn-execstack

include $(shell cedev-config --makefile)

build: $(BINDIR)/ARMFW.8xv

$(BINDIR)/ARMFW.8xv: ../fw/build/firmware.bin ../VERSION header.py makefile
	@mkdir -p $(@D) $(OBJDIR)
	@python3 header.py $< $(OBJDIR)/armfw.bin
	$(CONVBIN) -j bin -i $(OBJDIR)/armfw.bin -p zx7 -i $< -k 8xv -n ARMFW -r -o $@
