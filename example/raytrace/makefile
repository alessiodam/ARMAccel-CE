NAME = ARMRAY
DESCRIPTION = "eZ80 and ARM raytracer"
COMPRESSED = NO
ARCHIVED = YES

CFLAGS = -Wall -Wextra -Oz
LTOFLAGS = $(filter-out -I%,$(CFLAGS))
EXTRA_LDFLAGS += --no-warn-execstack
EXTRA_PRE_LDFLAGS += --no-warn-execstack

ARMACCEL_PROGRAM = YES
ARMACCEL_KERNELS = src/accelkernel
ARMACCEL_BUILD = obj/accelkernel
include ../../kernel/kernel.mk
include $(shell cedev-config --makefile)
