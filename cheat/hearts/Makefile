# SPDX-License-Identifier: GPL-2.0-only
# Infinite hearts module (an NSO that kaiHEN's LayeredFS adds to the game).
# Based on kaiHEN's attach/Makefile.
DEVKITPRO ?= /opt/devkitpro
LIBOUNCE ?= $(DEVKITPRO)/libounce
include $(LIBOUNCE)/switch2_cpu.mk
PREFIX := $(DEVKITPRO)/devkitA64/bin/aarch64-none-elf-
OUT := build
ARCH := $(SWITCH2_CPU) -mtp=soft -fPIC -ffixed-x18
CFLAGS := $(ARCH) -std=gnu11 -O2 -Wall -Wextra -Werror -fvisibility=hidden \
    -ffunction-sections -fno-stack-protector -D__SWITCH__ -D__SWITCH2__ -I$(LIBOUNCE)/include

all: $(OUT)/subsdk9

$(OUT):
	mkdir -p $@

$(OUT)/hearts.o: hearts.c | $(OUT)
	$(PREFIX)gcc $(CFLAGS) -c $< -o $@

$(OUT)/crt0.o: crt0.s | $(OUT)
	$(PREFIX)gcc $(ARCH) -c $< -o $@

$(OUT)/hearts.elf: $(OUT)/crt0.o $(OUT)/hearts.o module.ld
	$(PREFIX)gcc $(ARCH) -nostartfiles -shared -Wl,-T,module.ld -Wl,--gc-sections \
	    -Wl,-z,text -Wl,--build-id=sha1 -Wl,--hash-style=sysv -Wl,-init=heartsInit \
	    -Wl,-Bsymbolic -Wl,--exclude-libs=ALL \
	    $(OUT)/crt0.o $(OUT)/hearts.o -L$(LIBOUNCE)/lib -lounce_core -lc -lgcc -o $@

$(OUT)/subsdk9: $(OUT)/hearts.elf
	$(DEVKITPRO)/tools/bin/elf2nso $< $@

clean:
	rm -rf $(OUT)

.PHONY: all clean
