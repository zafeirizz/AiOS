# AiOS x86-64 platform

The x86-64 implementation is a separate platform target. It does not link
legacy 32-bit objects from `kernel/`.

## Build

On Linux with GCC and GNU binutils:

```sh
make -C arch/x86_64 clean all
file arch/x86_64/build/kernel.elf
readelf -h arch/x86_64/build/kernel.elf
```

The kernel is a freestanding ELF64 x86-64 executable linked at 1 MiB.
The GNU-EFI loader is built separately:

```sh
make -C arch/x86_64/boot/uefi clean all
```

The UEFI loader expects `kernel.elf` in the root of the EFI system
partition and the fallback application at `EFI/BOOT/BOOTX64.EFI`.
The OVMF smoke test assembles that layout and attempts a complete
firmware-to-kernel boot:

```sh
bash arch/x86_64/boot/uefi/ovmf-smoke-test.sh
```

The firmware integration is still under active validation. A successful
compile is not treated as proof of a successful firmware handoff; CI must
observe the kernel's serial entry and memory-map markers.

## Entry and boot protocol

The UEFI loader enters through the x86-64 GNU-EFI ABI, loads and validates
the ELF64 kernel, places its load segments at their required physical
addresses, builds the versioned `aios_boot_info_t` handoff, obtains the final
firmware memory map, calls `ExitBootServices`, and jumps to the kernel.
The handoff pointer is passed in RDI. The assembly entry installs a dedicated
16 KiB stack before calling C early initialization.

The boot protocol is deliberately independent of UEFI headers. It contains
the firmware memory map, kernel physical/virtual image information, ACPI RSDP
address and a framebuffer descriptor reserved for the graphics milestone.
The kernel validates the structure and every memory-map range before using
it. Firmware memory must not be accessed through stale boot-service
interfaces after `ExitBootServices`.

## Implemented x86-64 foundations

- Dedicated assembly entry, stack and ELF64 linker script.
- Bounds-checked ELF64 `ET_EXEC` parser with load-segment alignment, bounds,
  overlap, address-overflow and executable-entry validation.
- PE32+ UEFI loader with filesystem access, kernel placement, ACPI RSDP
  discovery, firmware memory-map conversion and ExitBootServices retry.
- COM1 early logging and boot-info validation.
- CPUID feature discovery, physical-address-width detection, EFER.NXE
  activation when supported, and CR0.WP supervisor write protection.
- Dedicated kernel/user GDT descriptors, a 64-bit TSS with a kernel entry
  stack, a 256-entry IDT, exception entry stubs and fatal exception reporting.
  Double faults use a dedicated IST stack.
- Checked memory-map traversal, including extended/unaligned descriptor
  layouts, overlap rejection and overflow-safe usable-memory accounting.
- Bitmap-backed 4 KiB physical frame allocator. The UEFI loader sizes and
  allocates its bitmap from the highest usable physical address, passes it
  through the boot protocol, and the kernel initializes it after validating
  the firmware map. Only complete pages inside usable regions become free.
- Four-level x86-64 page-table mapper for 4 KiB and 2 MiB pages. It validates
  canonical address ranges, page alignment, physical-address width, leaf
  flags and existing mappings; it creates intermediate tables through
  caller-provided allocation and physical-to-virtual resolution callbacks.
- Hosted tests for memory-map analysis, low-memory/frame reservations, ELF
  parsing, firmware descriptor conversion, 4 KiB/2 MiB page mappings and
  canonical-address boundary checks.

## Deliberately not activated yet

The frame allocator is initialized during boot and allocates one test page.
The kernel now installs its own GDT, TSS and IDT, uses an IST stack for
double faults, enables NXE when supported and sets CR0.WP. External IRQ
delivery remains disabled and the PIC/APIC interrupt controller is not
initialized.
The page-table mapper is compiled into the kernel and host-tested, but is not
yet used to replace the firmware's active page tables.
That activation requires an explicit reservation/ownership plan for the
kernel image, loader allocations, boot-info structure, memory-map storage,
allocator bitmap, page-table pages, stack and framebuffer. It also requires
an identity/higher-half mapping policy and an explicit page-permission plan. The kernel currently validates the handoff,
reports usable memory, and halts.

The scheduler, Ring 3 process entry, syscall ABI, IPC, native AiFS filesystem,
AEX executable loader, user-space services and cross-architecture ports remain
future implementation milestones. Windows PE, Linux ELF/AppImage and macOS
Mach-O compatibility require separate ABI/runtime layers; they are not
provided merely by the x86-64 kernel.
