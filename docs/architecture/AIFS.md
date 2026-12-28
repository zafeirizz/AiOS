# AiFS — Native AiOS Filesystem

**Status:** Requirements and on-disk design direction; not yet implemented.

## 1. Goals

AiFS is the native writable filesystem for AiOS. It should provide reliable metadata updates, efficient allocation for both small files and large extents, directories, permissions and recovery after an interrupted operation.

AiFS is a new format. Existing MyFS, FAT32 and ZFSX code is not silently reclassified as AiFS.

## 2. Design direction

The proposed v1 design is a journaled, extent-based filesystem with:

- A versioned superblock and redundant critical metadata.
- Allocation groups or equivalent bounded allocation regions.
- Extent-based file data mapping.
- A metadata tree for inode/object lookup and directory entries.
- A journal or copy-on-write transaction mechanism with a documented commit protocol.
- Checksums for critical metadata.
- Explicit feature flags and reserved fields for forward compatibility.
- File ownership, permissions and timestamps.
- A clean unmount and recovery path.

The exact tree structure, block size, journal format and checksum algorithm remain open until the transaction model and recovery tests are designed.

## 3. Crash consistency

Every metadata-changing operation must define its atomicity boundary. The implementation must order writes so that after power loss the filesystem is either at the previous committed state or the new committed state, not an arbitrary mixture.

The recovery procedure must be deterministic and bounded. Recovery must validate journal records and checksums before replaying them. A malformed journal must not cause arbitrary writes.

## 4. VFS boundary

Filesystem implementations plug into a versioned VFS interface. The VFS owns namespace/mount routing and file-handle lifecycle; a filesystem owns its on-disk metadata and block allocation. User applications access files through syscalls and handles, not direct filesystem structure pointers.

The current legacy VFS is not yet a safe user ABI: its descriptor table is global, its file position handling is incomplete, and path/mount validation needs hardening. The new VFS contract must use per-process handles, explicit offsets and lengths, defined errors and concurrency rules.

## 5. Interoperability

FAT is useful for EFI System Partitions and removable-media exchange. NTFS, ext4 and APFS support are separate compatibility efforts. Read-only support, read-write support and recovery support must be reported separately for each filesystem.

## 6. Required tests

- Format, mount and unmount.
- Create, read, overwrite, append, rename and delete.
- Directory creation and traversal.
- Large files and fragmented allocation.
- Full-volume and out-of-space behavior.
- Metadata checksum failure.
- Power-loss injection at each transaction stage.
- Journal replay and repeated recovery.
- Concurrent access and handle lifetime.
- Fuzzed malformed superblocks, trees and journal records.

AiFS v1 is not ready to ship until the recovery and corruption test suite passes.
