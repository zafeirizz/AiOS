#include <stdint.h>
#include "uefi_memory_map.h"

#define UEFI_DESCRIPTOR_MIN_SIZE 40u
#define UEFI_PAGE_SIZE UINT64_C(4096)

enum {
    UEFI_RESERVED_MEMORY = 0,
    UEFI_LOADER_CODE = 1,
    UEFI_LOADER_DATA = 2,
    UEFI_BOOT_SERVICES_CODE = 3,
    UEFI_BOOT_SERVICES_DATA = 4,
    UEFI_RUNTIME_SERVICES_CODE = 5,
    UEFI_RUNTIME_SERVICES_DATA = 6,
    UEFI_CONVENTIONAL_MEMORY = 7,
    UEFI_UNUSABLE_MEMORY = 8,
    UEFI_ACPI_RECLAIM_MEMORY = 9,
    UEFI_ACPI_MEMORY_NVS = 10,
    UEFI_MEMORY_MAPPED_IO = 11,
    UEFI_MEMORY_MAPPED_IO_PORT_SPACE = 12,
    UEFI_PAL_CODE = 13,
    UEFI_PERSISTENT_MEMORY = 14
};

static uint32_t read_u32(const uint8_t *p) {
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static uint64_t read_u64(const uint8_t *p) {
    return (uint64_t)read_u32(p) | ((uint64_t)read_u32(p + 4) << 32);
}

static int multiply_pages(uint64_t pages, uint64_t *bytes) {
    if (pages > UINT64_MAX / UEFI_PAGE_SIZE) return 0;
    *bytes = pages * UEFI_PAGE_SIZE;
    return 1;
}

static uint32_t aios_type(uint32_t type) {
    switch (type) {
    case UEFI_CONVENTIONAL_MEMORY:
        return AIOS_MEMORY_USABLE;
    case UEFI_LOADER_CODE:
    case UEFI_LOADER_DATA:
    case UEFI_BOOT_SERVICES_CODE:
    case UEFI_BOOT_SERVICES_DATA:
        /* Reclaim only after ExitBootServices has succeeded. */
        return AIOS_MEMORY_LOADER_RECLAIM;
    case UEFI_ACPI_RECLAIM_MEMORY:
        return AIOS_MEMORY_ACPI_RECLAIM;
    case UEFI_ACPI_MEMORY_NVS:
        return AIOS_MEMORY_ACPI_NVS;
    case UEFI_MEMORY_MAPPED_IO:
    case UEFI_MEMORY_MAPPED_IO_PORT_SPACE:
        return AIOS_MEMORY_MMIO;
    default:
        /* Runtime, reserved, unusable, PAL and unknown types stay reserved. */
        return AIOS_MEMORY_RESERVED;
    }
}

aios_uefi_map_status_t
aios_uefi_memory_map_convert(const void *source, size_t map_size,
                             size_t descriptor_size,
                             aios_memory_region_t *output,
                             size_t output_capacity, size_t *output_count) {
    const uint8_t *bytes = (const uint8_t *)source;
    size_t count, i;

    if (source == 0 || output == 0 || output_count == 0)
        return AIOS_UEFI_MAP_BAD_ARGUMENT;
    *output_count = 0;

    if (descriptor_size < UEFI_DESCRIPTOR_MIN_SIZE ||
        map_size == 0 || map_size % descriptor_size != 0)
        return AIOS_UEFI_MAP_BAD_LAYOUT;

    count = map_size / descriptor_size;
    if (count > output_capacity)
        return AIOS_UEFI_MAP_OUTPUT_TOO_SMALL;

    for (i = 0; i < count; ++i) {
        const uint8_t *descriptor = bytes + i * descriptor_size;
        uint32_t type = read_u32(descriptor);
        uint64_t base = read_u64(descriptor + 8);
        uint64_t pages = read_u64(descriptor + 24);
        uint64_t length;

        if (pages == 0 || !multiply_pages(pages, &length) ||
            UINT64_MAX - base < length)
            return AIOS_UEFI_MAP_RANGE_OVERFLOW;

        output[i].base = base;
        output[i].length = length;
        output[i].type = aios_type(type);
        output[i].attributes = (uint32_t)read_u64(descriptor + 32);
    }

    *output_count = count;
    return AIOS_UEFI_MAP_OK;
}
