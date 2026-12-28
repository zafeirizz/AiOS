#ifndef AIOS_X86_64_MEMORY_MAP_H
#define AIOS_X86_64_MEMORY_MAP_H

#include <stdint.h>
#include "boot_protocol.h"

typedef enum {
    AIOS_MEMORY_MAP_OK = 0,
    AIOS_MEMORY_MAP_BAD_ARGUMENT,
    AIOS_MEMORY_MAP_BAD_LAYOUT,
    AIOS_MEMORY_MAP_ADDRESS_OVERFLOW,
    AIOS_MEMORY_MAP_REGION_OVERFLOW,
    AIOS_MEMORY_MAP_TOTAL_OVERFLOW
} aios_memory_map_status_t;

typedef struct {
    uint64_t region_count;
    uint64_t usable_region_count;
    uint64_t usable_bytes;
} aios_memory_map_summary_t;

/*
 * Analyze the loader-provided memory map.
 *
 * The caller must ensure the complete map range is mapped and readable before
 * calling this function. This routine validates arithmetic and record layout;
 * it cannot prove that an arbitrary physical address is mapped.
 */
aios_memory_map_status_t
aios_memory_map_analyze(const aios_boot_info_t *boot_info,
                        aios_memory_map_summary_t *summary);

#endif
