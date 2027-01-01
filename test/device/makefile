NAME = ARMCHECK
DESCRIPTION = "ARMAccel hardware tests"
COMPRESSED = YES
ARCHIVED = YES
HAS_PRINTF = NO
CFLAGS = -Wall -Wextra -Oz -I$(OBJDIR)
LTOFLAGS = $(filter-out -I%,$(CFLAGS))
EXTRA_LDFLAGS += --no-warn-execstack
EXTRA_PRE_LDFLAGS += --no-warn-execstack
DEPS = $(OBJDIR)/cases.h
EXTRA_USERHEADERS = ../../fw/build/mandelbrot.h ../../fw/build/scan.h

include $(shell cedev-config --makefile)

$(OBJDIR)/cases.h: cases.py ../../VERSION $(wildcard ../firmware/*.py) $(wildcard ../../fw/crypto/*.c)
	$(MAKE) -C ../firmware
	@mkdir -p $(@D)
	python3 cases.py $@
