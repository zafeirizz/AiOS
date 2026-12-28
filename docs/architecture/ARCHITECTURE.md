# AiOS Architecture — v1

**Status:** Accepted direction; implementation is incremental.  
**Target:** Independent operating system with a hybrid kernel.  
**First new platform:** x86-64, UEFI-first.  
**Legacy platform:** Existing 32-bit Multiboot2 build remains available during the transition.

## 1. Design goals

1. AiOS is its own operating system, not a Linux distribution and not a Windows compatibility fork.
2. Native applications use an AiOS-owned ABI, runtime and executable format.
3. Kernel mechanisms stay small and auditable; policy and complex device services move to user space where practical.
4. CPU architecture support is independent of application ABI compatibility.
5. Existing working AiOS subsystems are preserved where they can be cleanly adapted.
6. No new platform is considered supported until it builds, boots in an emulator and passes its platform tests.

## 2. Kernel model: hybrid

The kernel owns privileged mechanisms that require low latency or direct hardware access:

- CPU and interrupt entry/exit, exception handling and timers
- Scheduler and thread context switching
- Virtual memory, physical page allocation and address-space isolation
- System-call entry, validation and dispatch
- IPC primitives, handles and capability enforcement
- Kernel-side driver framework and essential boot/storage primitives
- VFS core and security enforcement hooks

User-space services own policy and complex functionality:

- Device discovery and device-management policy
- Filesystem implementations and storage management where feasible
- Network configuration and higher-level network services
- Graphics compositor/window server and audio services
- Application launch/session management

A driver may run in kernel space when it is essential for boot, performance-sensitive or cannot yet be isolated safely. The long-term default for complex drivers is user space with a narrow, versioned device interface. A crashed user driver should be restartable without taking down the kernel.

## 3. Layer boundaries

```
Applications
  Native AEX | Windows PE/Win32 | Linux ELF | macOS Mach-O
          |
Application environments and compatibility runtimes
          |
Stable AiOS user ABI: processes, threads, handles, IPC, files, memory
          |
User services: device, storage, network, graphics, audio, sessions
          |
Hybrid kernel: scheduler, VM, IPC, VFS core, security, syscalls
          |
HAL + kernel drivers
          |
x86-64 | AArch64 | RISC-V 64
          |
Hardware
```

Compatibility environments are optional subsystems. They must not define the native kernel ABI.

## 4. CPU architecture strategy

The first production development target is x86-64. AArch64 and RV64 are later ports.

Architecture-specific code belongs behind explicit interfaces for:

- Boot handoff and early CPU setup
- Interrupt controller and timer
- Page-table operations and TLB invalidation
- Context switch and syscall entry/return
- Atomic operations and memory barriers
- Per-CPU data and CPU feature discovery

Do not use a generic `void*` or a 32-bit integer to store a physical or virtual address in 64-bit code. Use fixed-width and pointer-width types deliberately. Keep architecture-specific register frames out of portable scheduler policy.

## 5. Boot strategy

The new platform is UEFI-first. The first loader is a PE32+ EFI application. It must:

1. Validate the platform and kernel image.
2. Collect the UEFI memory map, framebuffer information and ACPI RSDP.
3. Load the kernel and required boot modules.
4. Establish the documented boot-information structure.
5. Exit Boot Services using a current memory-map key.
6. Transfer control to the kernel using the x86-64 calling convention documented by the boot interface.

The kernel image format and native application format are separate decisions. The initial kernel may be ELF64 for tooling and loader simplicity. AEX is for native user applications, not a requirement for the bootloader.

## 6. Memory and privilege model

The x86-64 port must establish a clear higher-half kernel mapping and a documented user virtual-address range. User pages must not be supervisor-accessible by default; kernel pages must not be user-accessible. NX, write protection and SMEP/SMAP should be enabled when supported and correctly configured.

The bootloader owns firmware allocations until ExitBootServices. After handoff, the kernel becomes responsible for physical memory accounting. The physical allocator must be initialized from the UEFI memory map and must reserve the kernel image, boot information, page tables, modules and firmware-reserved regions.

## 7. System-call and IPC model

The user ABI is versioned independently of internal kernel structures. Syscalls use fixed-width arguments and defined error codes. Every user pointer and user buffer is validated and copied or pinned according to the syscall contract. Kernel pointers are never accepted as user handles.

IPC should support message passing and shared-memory channels. Access is granted through unforgeable handles/capabilities rather than global numeric object names. Kernel objects are referenced through per-process handle tables.

## 8. Filesystem strategy

AiOS uses a VFS namespace and filesystem driver interface. AiFS is the native writable filesystem. FAT support is useful for EFI/system interoperability. NTFS, ext4 and APFS support are separate compatibility projects and must not be implied by merely recognizing their disk formats.

AiFS v1 is specified separately in [AIFS.md](AIFS.md). The existing MyFS, FAT32 and ZFSX experiments remain legacy/experimental until they pass explicit filesystem tests.

## 9. Executable and compatibility strategy

AEX is the native executable container. Its ABI, loader contract, relocation model and dynamic-linking rules must be specified before freezing its on-disk header. See [AEX.md](AEX.md).

Windows PE/Win32, Linux ELF/syscall and macOS Mach-O/Darwin support require distinct compatibility environments. File extensions alone do not provide compatibility. Each environment needs an executable loader, syscall/API translation, runtime libraries, process semantics and architecture support.

Running an application built for another CPU requires native recompilation, emulation or binary translation. A file format is not CPU-neutral.

## 10. Repository migration rule

The current 32-bit source tree remains the legacy platform. New 64-bit code must be isolated under architecture/platform-specific directories until it has its own build and boot tests. Shared code is moved only after its assumptions are removed and tests exist. Do not silently compile 32-bit code into the 64-bit kernel.

## 11. Non-goals for v1

- Immediate full Windows/macOS/Linux application compatibility
- Supporting every CPU architecture at launch
- A monolithic rewrite of the current GUI, network stack and applications
- Claiming SMP, isolation or user mode before the relevant mechanisms are implemented and tested
- Freezing AEX or AiFS binary layouts before their requirements and recovery rules are reviewed
