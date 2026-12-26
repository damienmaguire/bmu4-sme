##
## Makefile for BMU4 Open-SBox firmware (BMU_Logic_V1, STM32F103RBT6).
## Based on the openinverter / ZombieVerter libopeninv + libopencm3 build.
## Target repository: https://github.com/damienmaguire/bmu4-sme (firmware/)
##
## This program is free software: you can redistribute it and/or modify
## it under the terms of the GNU General Public License as published by
## the Free Software Foundation, either version 3 of the License, or
## (at your option) any later version.
##

CPUFLAGS        = -mcpu=cortex-m3 -mthumb
ARCHDEF         = -DSTM32F1
BINARY          = bmu4_sbox
OUT_DIR         = obj
RELEASE_DIR     = firmware-out
MAPFILE         = $(OUT_DIR)/$(BINARY).map
LDSCRIPT        = stm32_f103rb.ld
OPENCM3_LIB     = opencm3_stm32f1
OPENCM3_TARGETS = stm32/f1

PREFIX         ?= arm-none-eabi
SIZE            = $(PREFIX)-size
CC              = $(PREFIX)-gcc
CPP             = $(PREFIX)-g++
LD              = $(PREFIX)-gcc
OBJCOPY         = $(PREFIX)-objcopy
MKDIR_P         = mkdir -p

CFLAGS          = -Os -Wall -Wextra -Ilibopeninv/include -Iinclude/ -Ilibopencm3/include \
                  -fno-common -fno-builtin -pedantic $(ARCHDEF) -DMAX_USER_MESSAGES=8 \
                  $(CPUFLAGS) -std=gnu99 -ffunction-sections -fdata-sections -ggdb3
CPPFLAGS        = -Os -Wall -Wextra -Ilibopeninv/include -Iinclude/ -Ilibopencm3/include \
                  -fno-common -std=c++17 -pedantic $(ARCHDEF) -DMAX_USER_MESSAGES=8 \
                  $(CPUFLAGS) -ffunction-sections -fdata-sections -fno-builtin -fno-rtti \
                  -fno-exceptions -fno-unwind-tables -ggdb3
LDFLAGS         = -Llibopencm3/lib -T$(LDSCRIPT) -march=armv7 -nostartfiles \
                  -Wl,--gc-sections,--no-warn-rwx-segments,-Map,$(MAPFILE)

# Application object files
APP_OBJS        = main.o hwinit.o terminal_prj.o \
                  tpl_mc33664.o bmu4_afe.o sbox_can.o contactor_ctrl.o

# libopeninv object files
LIB_OBJS        = params.o param_save.o digio.o stm32_can.o canhardware.o \
                  canmap.o cansdo.o sdocommands.o terminal.o terminalcommands.o \
                  my_string.o my_fp.o printf.o errormessage.o stm32scheduler.o

OBJSL           = $(APP_OBJS) $(LIB_OBJS)
OBJS            = $(patsubst %.o,$(OUT_DIR)/%.o,$(OBJSL))

VPATH           = src/ libopeninv/src/

.PHONY: all clean release get-deps

all: get-deps $(BINARY).elf $(BINARY).bin $(BINARY).hex

# Build libopencm3 for STM32F1 on a fresh clone (same as the 8HP-TCU Makefile).
get-deps:
ifneq ($(shell test -s libopencm3/lib/lib$(OPENCM3_LIB).a && echo -n yes),yes)
	git submodule update --init
	$(MAKE) -C libopencm3 TARGETS=$(OPENCM3_TARGETS)
endif

$(OUT_DIR): get-deps
	$(MKDIR_P) $(OUT_DIR)

$(RELEASE_DIR):
	$(MKDIR_P) $(RELEASE_DIR)

$(OUT_DIR)/%.o: %.c | $(OUT_DIR)
	$(CC) $(CFLAGS) -o $@ -c $<

$(OUT_DIR)/%.o: %.cpp | $(OUT_DIR)
	$(CPP) $(CPPFLAGS) -o $@ -c $<

$(BINARY).elf: get-deps $(OBJS) $(LDSCRIPT)
	$(LD) $(LDFLAGS) -o $@ $(OBJS) -l$(OPENCM3_LIB) -lgcc -lc -lnosys
	$(SIZE) $@

$(BINARY).bin: $(BINARY).elf
	$(OBJCOPY) -Obinary $< $@

$(BINARY).hex: $(BINARY).elf
	$(OBJCOPY) -Oihex $< $@

release: all | $(RELEASE_DIR)
	cp $(BINARY).bin $(RELEASE_DIR)/$(BINARY).bin
	cp $(BINARY).hex $(RELEASE_DIR)/$(BINARY).hex
	(cd $(RELEASE_DIR) && sha256sum $(BINARY).bin $(BINARY).hex > SHA256SUMS.txt)

clean:
	rm -rf $(OUT_DIR) $(RELEASE_DIR) $(BINARY).elf $(BINARY).bin $(BINARY).hex
