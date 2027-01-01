NAME = ARMDEMO
DESCRIPTION = "ARMAccel demo"
COMPRESSED = $(if $(PLAIN),NO,YES)
COMPRESSED_MODE = zx7
ARCHIVED = YES

CFLAGS = -Wall -Wextra -Oz -DUI_COMMANDS=2048 -DUI_FOCUSABLES=24
LTOFLAGS = $(filter-out -I%,$(CFLAGS))
EXTRA_LDFLAGS += --no-warn-execstack
EXTRA_PRE_LDFLAGS += --no-warn-execstack

# These lines build the kernels. kernel.mk compiles every src/accelkernel/NAME.c for the ARM chip and turns it into a
# header NAME.h, with the machine code in an array called NAME. It needs arm-none-eabi-gcc.
ARMACCEL_PROGRAM = YES
ARMACCEL_KERNELS = src/accelkernel
ARMACCEL_BUILD = obj/accelkernel
include ../../kernel/kernel.mk
# CEUI draws the user interface. It has to be in a folder next to ARMAccel.
CEUI ?= ../../../CEUI
UI_THEME = default
include $(CEUI)/ui.mk
include $(shell cedev-config --makefile)
