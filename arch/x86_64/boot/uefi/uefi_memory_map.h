#ifndef AIOS_X86_64_UEFI_MEMORY_MAP_H
#define AIOS_X86_64_UEFI_MEMORY_MAP_H

#include <stddef.h>
#include <stdint.h>
#include "../../include/boot_protocol.h"

typedef enum {
    AIOS_UEFI_MAP_OK = 0,
    AIOS_UEFI_MAP_BAD_ARGUMENT,
    AIOS_UEFI_MAP_BAD_LAYOUT,
    AIOS_UEFI_MAP_OUTPUT_TOO_SMALL,
    AIOS_UEFI_MAP_RANGE_OVERFLOW
} aios_uefi_map_status_t;

/*
 * Convert the UEFI GetMemoryMap wire format into AiOS boot-protocol records.
 * UEFI descriptors have a 40-byte defined prefix; descriptor_size may be
 * larger and is respected when advancing through the source map.
 *
 * The source buffer must remain readable for map_size bytes. Output storage
 * must not overlap the source buffer.
 */
aios_uefi_map_status_t
aios_uefi_memory_map_convert(const void *source, size_t map_size,
                             size_t descriptor_size,
                             aios_memory_region_t *output,
                             size_t output_capacity, size_t *output_count);

#endif
