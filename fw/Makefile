CROSS ?= arm-none-eabi-
CHIP := -mcpu=cortex-m0plus -mthumb
CFLAGS := $(CHIP) -O2 -std=gnu11 -ffreestanding -fno-tree-loop-distribute-patterns -ffunction-sections \
          -fdata-sections -fno-strict-aliasing -Iinclude
CHIP_HEADERS := -D__SAMD21E18A__ -DDONT_USE_CMSIS_INIT -isystem vendor/atmel/asf/sam0/include/samd21 \
                -isystem vendor/cmsis/CMSIS/Core/Include
BEARSSL := -Ivendor/bearssl/inc -Ivendor/bearssl/src -DBR_ARMEL_CORTEXM_GCC=1 -DBR_MAX_RSA_SIZE=4096
B := build

BEARSSL_SOURCES := codec/ccopy codec/dec32be codec/dec64be codec/enc32be codec/enc64be ec/ec_prime_i15 \
                   ec/ec_secp256r1 ec/ec_secp384r1 ec/ec_secp521r1 ec/ecdsa_i15_sign_raw ec/ecdsa_i15_vrfy_raw \
                   hash/sha2big hash/sha2small int/i15_add int/i15_bitlen int/i15_decmod int/i15_decode \
                   int/i15_decred int/i15_encode int/i15_fmont int/i15_iszero \
                   int/i15_modpow2 int/i15_montmul int/i15_mulacc int/i15_muladd int/i15_ninv15 int/i15_reduce \
                   int/i15_rshift int/i15_sub int/i15_tmont mac/hmac rand/hmac_drbg rsa/rsa_i15_pub
OURS := $(wildcard src/*.c crypto/*.c)
LIBRARIES := $(BEARSSL_SOURCES:%=vendor/bearssl/src/%.c) $(wildcard crypto/x25519/*.c)
ASSEMBLY := $(wildcard crypto/*.s crypto/x25519/*.s)
OBJS := $(OURS:%.c=$B/%.o) $(LIBRARIES:%.c=$B/%.o) $(ASSEMBLY:%.s=$B/%.o)
KERNELS := mandelbrot peek bench scan

all: $B/firmware.bin $(KERNELS:%=$B/%.h)

$B/src/commands.o: ../VERSION
$B/src/commands.o: CFLAGS += -DFW_RELEASE=$(shell tr . , < ../VERSION)

$(OURS:%.c=$B/%.o): CFLAGS += -Wall -Wextra $(CHIP_HEADERS) $(BEARSSL)
$(LIBRARIES:%.c=$B/%.o): CFLAGS += -w -fno-if-conversion -fno-if-conversion2 $(BEARSSL)

vendor/.fetched: vendor.sh
	./vendor.sh
$(BEARSSL_SOURCES:%=vendor/bearssl/src/%.c): | vendor/.fetched ;
$(OBJS): | vendor/.fetched

$B/%.o: %.c Makefile
	@mkdir -p $(@D)
	$(CROSS)gcc $(CFLAGS) -MMD -c $< -o $@
$B/%.o: %.s
	@mkdir -p $(@D)
	$(CROSS)as $(CHIP) $< -o $@
$B/firmware.elf: $(OBJS) app.ld
	$(CROSS)gcc $(CHIP) -nostdlib -Wl,--gc-sections -T app.ld $(OBJS) -lgcc -o $@
	$(CROSS)size $@
$B/firmware.bin: $B/firmware.elf
	$(CROSS)objcopy -O binary $< $@

include ../kernel/kernel.mk

clean:
	rm -rf $B

.PHONY: all clean
-include $(OBJS:.o=.d)
