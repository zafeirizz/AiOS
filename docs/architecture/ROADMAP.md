# AiOS Platform Roadmap

This roadmap separates architecture decisions from claims of implemented functionality. A milestone is complete only when its acceptance tests pass.

## Phase 0 — Baseline and architecture (current)

- [x] Preserve the existing 32-bit Multiboot2/GRUB platform as the legacy baseline.
- [x] Create an isolated development branch for the redesign.
- [x] Define hybrid-kernel boundaries and the x86-64-first strategy.
- [x] Define the boot, address-space, ABI and compatibility principles.
- [ ] Record a reproducible baseline build and QEMU boot result for the legacy target.
- [ ] Add automated checks for formatting, compilation and image generation.

## Phase 1 — x86-64 UEFI bring-up

- [ ] Add a PE32+ UEFI loader and a documented boot-information structure.
- [ ] Load a minimal ELF64 kernel and exit UEFI Boot Services correctly.
- [ ] Enter long mode with a known stack, page tables and serial output.
- [ ] Parse UEFI memory map, ACPI RSDP and framebuffer information.
- [ ] Add QEMU OVMF boot test; retain a serial log as an artifact.
- [ ] Add panic reporting and a deterministic halt path.

**Exit criteria:** The x86-64 kernel boots in QEMU/OVMF, reports firmware memory information over serial and halts cleanly. No legacy 32-bit object is linked into this image.

## Phase 2 — kernel foundations

- [ ] Physical page allocator driven by the UEFI memory map.
- [ ] Kernel virtual memory manager and higher-half mapping.
- [ ] Guarded kernel stacks and per-CPU data.
- [ ] GDT/TSS, IDT, exception diagnostics and APIC timer.
- [ ] Kernel heap built on the page allocator.
- [ ] Architecture-independent scheduler interfaces.
- [ ] Tests for allocator invariants and mapping permissions.

**Exit criteria:** Kernel tests verify allocation/free, mapping/unmapping, protection bits and exception reporting.

## Phase 3 — process and user ABI

- [ ] Define process, thread, handle and capability objects.
- [ ] Define user virtual-address layout and guarded stacks.
- [ ] Implement privilege-safe syscall entry/return.
- [ ] Validate every user pointer and buffer.
- [ ] Implement a minimal user ELF64 loader for bring-up only.
- [ ] Start a ring-3 test program and verify isolation.
- [ ] Add IPC message passing and shared-memory primitives.

**Exit criteria:** A user program can make a documented syscall; invalid pointers are rejected; a faulting user task does not corrupt kernel memory.

## Phase 4 — native storage

- [ ] Implement block-device abstraction and partition discovery.
- [ ] Specify and implement AiFS v1.
- [ ] Add crash-consistency and corruption tests.
- [ ] Integrate AiFS with VFS and per-process file handles.
- [ ] Keep FAT support as an interoperability filesystem.

**Exit criteria:** Create, read, write, rename and delete survive reboot tests; interrupted writes leave a recoverable filesystem.

## Phase 5 — native runtime and applications

- [ ] Freeze the user ABI v1.
- [ ] Implement AEX loader and validation.
- [ ] Implement native dynamic linker and standard library.
- [ ] Move core applications out of kernel space.
- [ ] Add service manager, logging and package/install format.

**Exit criteria:** A native AEX application can start, use files and IPC, and exit without kernel-mode application code.

## Phase 6 — user-space services and hardware

- [ ] Device manager and user-driver protocol.
- [ ] Storage and network services.
- [ ] Graphics server/compositor and audio service.
- [ ] Restartable user-space service supervision.
- [ ] Port selected existing AiOS drivers after interface review.

## Phase 7 — compatibility environments

Each environment is an independent project with explicit API coverage and tests:

- [ ] Linux ELF environment and a documented subset of Linux syscalls.
- [ ] Windows PE/Win32 loader and API compatibility subset.
- [ ] macOS Mach-O/Darwin environment, subject to API and platform constraints.
- [ ] Cross-architecture execution through emulation/translation where feasible.

Do not label an environment compatible based only on loading a file. Publish a tested API/ABI coverage matrix.

## Phase 8 — additional CPU architectures

- [ ] AArch64 UEFI boot and architecture HAL.
- [ ] RV64 boot and architecture HAL.
- [ ] Run the same architecture-independent kernel tests on all supported targets.

## Immediate implementation order

1. UEFI loader + ELF64 kernel handoff.
2. Serial logging and memory-map parsing.
3. Physical memory allocator.
4. Virtual memory and interrupt foundation.
5. User-mode transition and syscall validation.

This order avoids building filesystems, application compatibility or GUI services on top of an unproven execution and memory model.
