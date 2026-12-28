#ifndef AIOS_X86_64_BOOT_PROTOCOL_H
#define AIOS_X86_64_BOOT_PROTOCOL_H

/*
 * AiOS x86-64 boot handoff protocol.
 *
 * This is a versioned contract between the PE32+ UEFI loader and the
 * x86-64 kernel. The loader owns firmware allocations until ExitBootServices
 * succeeds. After handoff, the kernel owns the memory described here.
 *
 * Keep this header independent of UEFI headers so the kernel can consume
 * the handoff without linking against firmware definitions.
 */

#include <stdint.h>

#define AIOS_BOOT_INFO_MAGIC   UINT64_C(0x41494F53424F4F54) /* "AIOSBOOT" */
#define AIOS_BOOT_INFO_VERSION 1u

#define AIOS_MEMORY_USABLE          1u
#define AIOS_MEMORY_RESERVED        2u
#define AIOS_MEMORY_ACPI_RECLAIM    3u
#define AIOS_MEMORY_ACPI_NVS        4u
#define AIOS_MEMORY_MMIO            5u
#define AIOS_MEMORY_LOADER_RECLAIM  6u
#define AIOS_MEMORY_KERNEL          7u
#define AIOS_MEMORY_FRAMEBUFFER     8u

#define AIOS_FRAMEBUFFER_RGB        1u
#define AIOS_FRAMEBUFFER_BGR        2u

/* Boot-info reserved slots used by boot protocol v1. */
#define AIOS_BOOT_RESERVED_FRAME_BITMAP_ADDRESS 0u
#define AIOS_BOOT_RESERVED_FRAME_BITMAP_SIZE    1u

typedef struct {
    uint64_t base;
    uint64_t length;
    uint32_t type;
    uint64_t attributes;
} aios_memory_region_t;

typedef struct {
    uint64_t address;
    uint64_t size;
    uint32_t width;
    uint32_t height;
    uint32_t pitch_bytes;
    uint32_t format;
} aios_framebuffer_info_t;

typedef struct {
    uint64_t magic;
    uint32_t version;
    uint32_t structure_size;

    uint64_t memory_map_address;
    uint64_t memory_map_entries;
    uint64_t memory_map_entry_size;

    uint64_t kernel_physical_base;
    uint64_t kernel_virtual_base;
    uint64_t kernel_image_size;

    uint64_t rsdp_address;
    aios_framebuffer_info_t framebuffer;

    uint64_t reserved[8];
} aios_boot_info_t;

/*
 * Contract requirements:
 * - All addresses and sizes are byte counts, not page counts.
 * - The memory map is an array of aios_memory_region_t records.
 * - memory_map_entry_size is at least sizeof(aios_memory_region_t).
 * - The kernel validates every range and multiplication before use.
 * - Unknown versions are rejected; larger structure_size values are allowed
 *   only when the known prefix is valid.
 * - No pointer in this structure is trusted without range validation.
 */
#endif
