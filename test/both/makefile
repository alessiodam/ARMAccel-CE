NAME = ARMTEST
DESCRIPTION = "armaccel and lwIP-CE together"
COMPRESSED = NO
ARCHIVED = YES
BSSHEAP_LOW ?= 0xD06AC6

CFLAGS = -Wall -Wextra -Oz $(EXTRA)
EXTRA_LDFLAGS += --no-warn-execstack
EXTRA_PRE_LDFLAGS += --no-warn-execstack

include $(shell cedev-config --makefile)
