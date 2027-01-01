ARMACCEL_KERNEL_DIR := $(patsubst %/,%,$(dir $(lastword $(MAKEFILE_LIST))))
ARMACCEL_CROSS ?= arm-none-eabi-
ARMACCEL_KERNELS ?= $(ARMACCEL_KERNEL_DIR)/../kernels
ARMACCEL_BUILD ?= build
ARMACCEL_CFLAGS ?= -O2 -Wall -Wextra
ARMACCEL_KERNEL_FLAGS := -mcpu=cortex-m0plus -mthumb -std=gnu11 -ffreestanding -nostdlib -ffunction-sections \
                         -fno-tree-loop-distribute-patterns -Wl,--no-warn-rwx-segments

$(ARMACCEL_BUILD)/%.h: $(ARMACCEL_KERNELS)/%.c $(wildcard $(ARMACCEL_KERNELS)/*) $(ARMACCEL_KERNEL_DIR)/kernel.ld
	@mkdir -p $(@D)
	$(ARMACCEL_CROSS)gcc $(ARMACCEL_KERNEL_FLAGS) $(ARMACCEL_CFLAGS) -T $(ARMACCEL_KERNEL_DIR)/kernel.ld $< -lgcc \
		-o $(ARMACCEL_BUILD)/$*.elf
	$(ARMACCEL_CROSS)objcopy -O binary $(ARMACCEL_BUILD)/$*.elf $(ARMACCEL_BUILD)/$*.bin
	$(ARMACCEL_KERNEL_DIR)/embed.sh $* $(ARMACCEL_BUILD)/$*.bin > $@

ifdef ARMACCEL_PROGRAM
override CFLAGS += -I$(ARMACCEL_BUILD)
override CSOURCES = $(sort $(filter-out $(ARMACCEL_KERNELS)/%,$(call rwildcard,$(SRCDIR),*.$(C_EXTENSION))) $(EXTRA_C_SOURCES))
EXTRA_USERHEADERS += $(patsubst $(ARMACCEL_KERNELS)/%.c,$(ARMACCEL_BUILD)/%.h,$(wildcard $(ARMACCEL_KERNELS)/*.c))
endif
