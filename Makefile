.SUFFIXES:
ifeq ($(strip $(DEVKITPRO)),)
$(error Set DEVKITPRO, or build inside the ounce-devkit image)
endif
include $(DEVKITPRO)/libounce/switch2_rules

TARGET  := oot-editor
BUILD   := build
ARCH    := -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE
CFLAGS  := -g -Wall -O2 -ffunction-sections $(ARCH) -D__SWITCH__
LDFLAGS  = -specs=$(DEVKITPRO)/libounce/switch.specs -g $(ARCH)

ifneq ($(BUILD),$(notdir $(CURDIR)))
export TOPDIR  := $(CURDIR)
export OUTPUT  := $(CURDIR)/$(TARGET)
export VPATH   := $(CURDIR)/source
export DEPSDIR := $(CURDIR)/$(BUILD)
export OFILES  := main.o save.o edits.o gear.o zip.o ui.o
export LD      := $(CC)
export INCLUDE := -I$(CURDIR)/source -I$(LIBNX)/include -I$(PORTLIBS)/include
export LIBPATHS := -L$(PORTLIBS)/lib -L$(LIBNX)/lib
export APP_TITLE := OOT Save Editor
export APP_AUTHOR := Port of OOT SW2SE by Traiver and contributors
export APP_VERSION := 0.4.0
export NROFLAGS = --nacp=$(OUTPUT).nacp --icon=$(TOPDIR)/icon.jpg

.PHONY: all clean
all:
	@mkdir -p $(BUILD)
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile
clean:
	@rm -rf $(BUILD) $(TARGET).nro $(TARGET).elf $(TARGET).nacp
else
all: $(OUTPUT).nro
$(OUTPUT).nro: $(OUTPUT).elf $(OUTPUT).nacp $(TOPDIR)/icon.jpg
$(OUTPUT).elf: $(OFILES)
$(OFILES): CFLAGS += $(INCLUDE)
LIBS := -ljpeg -lnx
-include $(DEPSDIR)/*.d
endif
