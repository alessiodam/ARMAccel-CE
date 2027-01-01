NAME = ARMAccel
PROGRAM = ARMACCEL
VERSION = 0.1.0
DESCRIPTION = "ARM coprocessor tool"
APPLICATION = $(if $(AS_PROGRAM),NO,YES)
APPLICATION_DESCRIPTION = $(DESCRIPTION)
APP_INLINE_MAX = 56000
COMPRESSED = NO
ARCHIVED = NO
CEUI ?= ../../CEUI
APP_TOOLS ?= ../../CE_app_tools

CFLAGS = -Wall -Wextra -Oz -I../lib -DUI_COMMANDS=2048 -DUI_FOCUSABLES=16 $(EXTRA)
LTOFLAGS = $(filter-out -I%,$(CFLAGS))
EXTRA_CSOURCES = $(wildcard ../lib/*.c)
LIBLOAD_LIBS = $(filter-out %/ARMACCEL.lib,$(wildcard $(shell cedev-config --prefix)/lib/libload/*.lib))
EXTRA_LDFLAGS += --no-warn-execstack
EXTRA_PRE_LDFLAGS += --no-warn-execstack

ifndef AS_PROGRAM
BSSHEAP_LOW = 0xD072C6
endif
include $(CEUI)/ui.mk
include $(shell cedev-config --makefile)

ifndef AS_PROGRAM
include $(APP_TOOLS)/app.mk
endif
