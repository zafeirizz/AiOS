# x86-64 platform

This directory is reserved for the new x86-64 platform port. It is intentionally separate from the current 32-bit implementation under `kernel/`.

## Planned responsibilities

- UEFI boot handoff contract (loader implementation may live under `boot/uefi/x86_64/`).
- Long-mode CPU setup and architecture-specific register definitions.
- GDT/TSS and IDT setup.
- Interrupt controller and timer backend.
- Page-table operations and TLB invalidation.
- Context-switch and syscall entry/return assembly.
- CPU feature discovery and per-CPU state.

## Rules

- Use a dedicated x86-64 cross compiler/toolchain and 64-bit linker flags.
- Do not link objects built with the legacy `-m32` flags.
- Keep portable kernel policy outside this directory.
- Use `uint64_t` for physical addresses and architecture-defined address types for virtual addresses.
- Document calling conventions at every assembly/C boundary.
- Add emulator tests before claiming a feature works.

The first milestone is a serial-only kernel booted by a PE32+ UEFI application under OVMF. The legacy GRUB/Multiboot2 build remains unchanged while this port is developed.
