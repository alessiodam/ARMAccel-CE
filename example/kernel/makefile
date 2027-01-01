NAME = ARMKERN
DESCRIPTION = "ARMAccel kernel example"
COMPRESSED = NO
ARCHIVED = YES

CFLAGS = -Wall -Wextra -Oz
LTOFLAGS = $(filter-out -I%,$(CFLAGS))
EXTRA_LDFLAGS += --no-warn-execstack
EXTRA_PRE_LDFLAGS += --no-warn-execstack

# These lines build the kernels. kernel.mk compiles every src/accelkernel/NAME.c for the ARM chip and turns it into a
# header NAME.h, with the machine code in an array called NAME. It needs arm-none-eabi-gcc.
ARMACCEL_PROGRAM = YES
ARMACCEL_KERNELS = src/accelkernel
ARMACCEL_BUILD = obj/accelkernel
include ../../kernel/kernel.mk
include $(shell cedev-config --makefile)
