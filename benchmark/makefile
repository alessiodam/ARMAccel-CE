NAME = ARMCRYPT
DESCRIPTION = "lwIP-CE crypto: eZ80 against ARM"
COMPRESSED = YES
COMPRESSED_MODE = zx7
ARCHIVED = YES
BSSHEAP_LOW = 0xD06AC6
CEUI ?= ../../CEUI
UI_THEME = default

CFLAGS = -Wall -Wextra -Oz -DUI_COMMANDS=2560 -DUI_FOCUSABLES=8 $(EXTRA)
LTOFLAGS = $(filter-out -I%,$(CFLAGS))
EXTRA_LDFLAGS += --no-warn-execstack
EXTRA_PRE_LDFLAGS += --no-warn-execstack

include $(CEUI)/ui.mk
include $(shell cedev-config --makefile)
