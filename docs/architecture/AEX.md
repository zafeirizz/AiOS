# AEX — AiOS Executable Format

**Status:** Requirements specification; binary layout is intentionally not frozen.

## 1. Purpose

AEX is the native executable container for AiOS applications. It identifies the target CPU and AiOS ABI, describes loadable segments and metadata, and supports validation before execution.

AEX is not the kernel boot image format. The initial UEFI loader may load an ELF64 kernel while the native user application format is developed.

## 2. Requirements

An AEX implementation must support:

- A fixed magic and versioned header.
- Explicit architecture and endianness identifiers.
- Explicit AiOS ABI version and minimum kernel ABI.
- Entry-point definition.
- Loadable segments with file offset, virtual address, file size, memory size and permissions.
- Alignment constraints and overflow-safe bounds checks.
- Read-only metadata and a section/string table where needed.
- Dynamic dependencies and relocations for position-independent executables.
- Optional symbols and debug metadata that can be stripped.
- Optional signature metadata for trusted distribution.
- A defined policy for unknown required features.

## 3. Security requirements

The loader must reject malformed files before mapping them. It must validate every offset and length against file size using overflow-safe arithmetic, reject overlapping or invalid segments, enforce architecture/ABI compatibility, enforce W^X (no writable-and-executable segment), and ensure the entry point lies inside an executable mapped segment.

Untrusted application files are data until validated. The loader must not trust a file's claimed sizes, offsets, permissions or dependency names.

Signatures authenticate publisher/content only when a trust policy and key management system exist. A signature field alone does not make an application trusted.

## 4. Linking model

The initial design should prefer position-independent executables and a small native dynamic linker. Relocations must be architecture-specific records interpreted by the loader, while dependency resolution and symbol semantics remain ABI-level contracts.

The ABI must define calling convention, register preservation, stack alignment, thread-local storage, error reporting, syscall convention, structure layout and versioning before AEX v1 is frozen.

## 5. Architecture identifiers

The format must use stable numeric identifiers, not compiler target strings. The initial planned targets are:

- x86-64
- AArch64
- RV64

An AEX binary targets one architecture unless a future fat-container extension is explicitly designed. Cross-architecture execution requires another compatible image or a translator/emulator.

## 6. Versioning and compatibility

The loader must distinguish:
- Format version: how to parse the container.
- ABI version: how the program interacts with AiOS.
- Required feature flags: features without which the program cannot run.
- Optional feature flags: capabilities the program can use when available.

Unknown optional metadata may be ignored. Unknown required features must cause a clear load failure. The project must publish ABI compatibility rules before promising backward compatibility.

## 7. Work remaining before AEX v1

1. Freeze native process and memory model.
2. Freeze user ABI and calling convention.
3. Choose static versus dynamic linking defaults.
4. Specify relocation types per architecture.
5. Specify dependency search and library versioning.
6. Specify signature/trust policy.
7. Define a reference parser, validator and malformed-file test corpus.

Until these decisions are tested, do not treat a provisional C struct as the permanent AEX disk format.
