CC      ?= gcc
LD      ?= ld
OBJCOPY ?= objcopy

BUILD := build
CFLAGS := -std=c11 -O2 -march=x86-64 -mtune=generic \
          -mno-sse4.1 -mno-sse4.2 -mno-avx -mno-bmi -mno-bmi2 \
          -Wall -Wextra -Werror -ffreestanding \
          -fno-stack-protector -fno-pic -fno-pie -fno-builtin \
          -m64 -mno-red-zone -mcmodel=small -Iinclude
LDFLAGS := -nostdlib -z max-page-size=0x1000 -T linker.ld

OBJECTS := $(BUILD)/entry.o $(BUILD)/gdt.o $(BUILD)/interrupts.o \
           $(BUILD)/descriptor_tables.o $(BUILD)/cpu_features.o \
           $(BUILD)/early.o $(BUILD)/memory_map.o \
           $(BUILD)/frame_allocator.o $(BUILD)/paging.o

.PHONY: all clean
all: $(BUILD)/kernel.elf

$(BUILD):
	mkdir -p $@

$(BUILD)/entry.o: kernel/entry.S | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/gdt.o: kernel/gdt.S | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/interrupts.o: kernel/interrupts.S | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/descriptor_tables.o: kernel/descriptor_tables.c include/descriptor_tables.h include/cpu_features.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/cpu_features.o: kernel/cpu_features.c include/cpu_features.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/early.o: kernel/early.c include/boot_protocol.h include/memory_map.h include/frame_allocator.h include/descriptor_tables.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/memory_map.o: kernel/memory_map.c include/memory_map.h include/boot_protocol.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/frame_allocator.o: kernel/frame_allocator.c include/frame_allocator.h include/memory_map.h include/boot_protocol.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/paging.o: kernel/paging.c include/paging.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/kernel.elf: $(OBJECTS) linker.ld
	$(LD) $(LDFLAGS) -o $@ $(OBJECTS)

clean:
	rm -rf $(BUILD)
