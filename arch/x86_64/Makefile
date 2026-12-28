CC      ?= gcc
LD      ?= ld
OBJCOPY ?= objcopy

BUILD := build
CFLAGS := -std=c11 -O2 -Wall -Wextra -Werror -ffreestanding \
          -fno-stack-protector -fno-pic -fno-pie -fno-builtin \
          -m64 -mno-red-zone -mcmodel=kernel -Iinclude
LDFLAGS := -nostdlib -z max-page-size=0x1000 -T linker.ld

OBJECTS := $(BUILD)/entry.o $(BUILD)/early.o

.PHONY: all clean
all: $(BUILD)/kernel.elf

$(BUILD):
	mkdir -p $@

$(BUILD)/entry.o: kernel/entry.S | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/early.o: kernel/early.c include/boot_protocol.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/kernel.elf: $(OBJECTS) linker.ld
	$(LD) $(LDFLAGS) -o $@ $(OBJECTS)

clean:
	rm -rf $(BUILD)
