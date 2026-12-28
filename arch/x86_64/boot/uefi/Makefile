CC ?= gcc
LD ?= ld
OBJCOPY ?= objcopy

EFI_INCLUDE ?= /usr/include/efi
EFI_ARCH_INCLUDE ?= /usr/include/efi/x86_64
EFI_CRT ?= /usr/lib/crt0-efi-x86_64.o
EFI_LINKER_SCRIPT ?= /usr/lib/elf_x86_64_efi.lds
EFI_LIBDIR ?= /usr/lib

BUILD := build
EFI_CFLAGS := -g -O2 -march=x86-64 -mtune=generic \
              -mno-sse4.1 -mno-sse4.2 -mno-avx -mno-bmi -mno-bmi2 \
              -Wall -Wextra -Werror -fpic -ffreestanding \
              -fno-stack-protector -fno-stack-check -fshort-wchar \
              -mno-red-zone -maccumulate-outgoing-args \
              -DEFI_FUNCTION_WRAPPER -I$(EFI_INCLUDE) -I$(EFI_ARCH_INCLUDE)
EFI_OBJECTS := $(BUILD)/loader.o $(BUILD)/elf64.o \
               $(BUILD)/uefi_memory_map.o $(BUILD)/handoff.o

.PHONY: all clean
all: $(BUILD)/BOOTX64.EFI

$(BUILD):
	mkdir -p $@

$(BUILD)/loader.o: loader.c elf64.h uefi_memory_map.h ../../include/boot_protocol.h | $(BUILD)
	$(CC) $(EFI_CFLAGS) -c $< -o $@

$(BUILD)/elf64.o: elf64.c elf64.h | $(BUILD)
	$(CC) $(EFI_CFLAGS) -c $< -o $@

$(BUILD)/uefi_memory_map.o: uefi_memory_map.c uefi_memory_map.h ../../include/boot_protocol.h | $(BUILD)
	$(CC) $(EFI_CFLAGS) -c $< -o $@

$(BUILD)/handoff.o: handoff.S | $(BUILD)
	$(CC) -fpic -mno-red-zone -c $< -o $@

$(BUILD)/loader.so: $(EFI_OBJECTS)
	$(LD) -nostdlib -znocombreloc -T $(EFI_LINKER_SCRIPT) -shared -Bsymbolic \
		-L$(EFI_LIBDIR) -Map=$(BUILD)/loader.map -o $@ $(EFI_CRT) $(EFI_OBJECTS) -lefi -lgnuefi

$(BUILD)/BOOTX64.EFI: $(BUILD)/loader.so
	readelf -h $<
	$(OBJCOPY) -I elf64-x86-64 -j .text -j .rodata -j '.rodata.*' \
		-j .sdata -j .sbss -j .data -j .bss -j .dynamic -j .dynsym \
		-j .rel -j .rela -j .reloc -O efi-app-x86_64 $< $@

clean:
	rm -rf $(BUILD)
