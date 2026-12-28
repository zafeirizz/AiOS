# x86-64 platform

This platform is separate from the legacy 32-bit implementation under
`kernel/`. Its first code milestone is a freestanding ELF64 kernel image.

## Build

On a Linux x86-64 host with GCC and GNU binutils:

```sh
make -C arch/x86_64 clean all
file arch/x86_64/build/kernel.elf
readelf -h arch/x86_64/build/kernel.elf
```

The output is an ELF64 x86-64 kernel linked at 1 MiB. It is not yet a
bootable UEFI image: a UEFI PE32+ loader still needs to load this ELF image,
collect the memory map and ACPI/framebuffer data, call ExitBootServices, and
transfer control according to the handoff contract.

## Entry contract

The loader must enter in 64-bit long mode with paging enabled and pass a
pointer to `aios_boot_info_t` in RDI. The kernel entry installs a 16 KiB
stack, then calls the C early-init routine. The kernel currently initializes
COM1 and validates the v1 handoff structure before halting.

## Current implementation

- Dedicated x86-64 assembly entry and stack.
- Bounds-checked ELF64 `ET_EXEC` parser for x86-64 kernel load segments,
  including alignment, file bounds, physical overlap and executable entry checks.
- Independent ELF64 linker script and build target.
- Freestanding COM1 serial output.
- Validation of boot-info magic, version, size and memory-map metadata.
- Checked memory-map traversal with overflow detection and usable-RAM accounting.
- Byte-wise descriptor reads, so firmware descriptor stride and unaligned
  map storage do not cause undefined unaligned structure accesses.
- Full 64-bit firmware memory attributes are preserved in the boot protocol.
- PE32+ UEFI application source and GNU-EFI build target; the loader reads
  `\\kernel.elf`, validates ELF64 load segments, allocates their physical
  pages, builds the versioned handoff, retries `ExitBootServices`, and jumps
  to the kernel using the documented RDI handoff ABI.
- Rejects overlapping physical memory descriptors to prevent ambiguous
  usable-memory accounting.
- Hosted unit tests for extended descriptor stride, unaligned map storage,
  malformed layouts, range overflow, total overflow and overlap.

No legacy `-m32` objects are linked into this image. The PE32+ UEFI loader
now has an ELF64 segment validator, firmware memory-map adapter, page-based
kernel placement, ACPI RSDP discovery and an `ExitBootServices` handoff path.
It is built with GNU-EFI. It is not yet considered boot-verified until the
OVMF/QEMU integration test confirms the complete firmware-to-kernel path.
