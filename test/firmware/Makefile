FW := ../../fw
B := build
SOURCES := $(wildcard $(FW)/crypto/*.[cs] $(FW)/crypto/x25519/*.[cs])
OBJS := $(patsubst $(FW)/%,$(FW)/build/%.o,$(basename $(SOURCES))) $B/bearssl.a

test: $B/crypto.elf
	cd $B && python3 ../run.py

$B/crypto.elf: main.c qemu.ld $(OBJS)
	@mkdir -p $B
	arm-none-eabi-gcc -mcpu=cortex-m0plus -mthumb -O1 -ffreestanding -nostdlib -Wall -Wextra -I$(FW)/include \
		-Wl,--gc-sections -Wl,--no-warn-rwx-segments -T qemu.ld main.c $(OBJS) $(FW)/build/src/memory.o -lgcc -o $@

$(filter-out $B/bearssl.a,$(OBJS)): firmware ;

$B/bearssl.a: firmware
	@mkdir -p $B
	rm -f $@
	arm-none-eabi-ar rcs $@ $$(find $(FW)/build/vendor/bearssl -name '*.o')

firmware:
	$(MAKE) -C $(FW)

clean:
	rm -rf $B

.PHONY: test firmware clean
