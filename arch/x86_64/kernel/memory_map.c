#include <stddef.h>
#include <stdint.h>
#include "../include/memory_map.h"

static int add_u64(uint64_t a, uint64_t b, uint64_t *result) {
    if (UINT64_MAX - a < b) return 0;
    *result = a + b;
    return 1;
}

/* Copy a wire-format record without assuming its address is aligned. */
static void copy_region(aios_memory_region_t *out, const uint8_t *in) {
    uint8_t *dst = (uint8_t *)out;
    size_t i;
    for (i = 0; i < sizeof(*out); ++i) dst[i] = in[i];
}

static int read_region(const aios_boot_info_t *info, uint64_t index,
                       aios_memory_region_t *out) {
    uint64_t offset = index * info->memory_map_entry_size;
    uint64_t address;
    if (!add_u64(info->memory_map_address, offset, &address) ||
        address > UINTPTR_MAX)
        return 0;
    copy_region(out, (const uint8_t *)(uintptr_t)address);
    return 1;
}

aios_memory_map_status_t
aios_memory_map_analyze(const aios_boot_info_t *boot_info,
                        aios_memory_map_summary_t *summary) {
    uint64_t bytes, map_end, i, j;
    aios_memory_map_summary_t result = {0, 0, 0};

    if (boot_info == NULL || summary == NULL)
        return AIOS_MEMORY_MAP_BAD_ARGUMENT;

    if (boot_info->memory_map_entries == 0 ||
        boot_info->memory_map_address == 0 ||
        boot_info->memory_map_entry_size < sizeof(aios_memory_region_t))
        return AIOS_MEMORY_MAP_BAD_LAYOUT;

    if (boot_info->memory_map_entries >
        UINT64_MAX / boot_info->memory_map_entry_size)
        return AIOS_MEMORY_MAP_ADDRESS_OVERFLOW;

    bytes = boot_info->memory_map_entries * boot_info->memory_map_entry_size;
    if (boot_info->memory_map_address > UINTPTR_MAX ||
        bytes > UINTPTR_MAX ||
        !add_u64(boot_info->memory_map_address, bytes, &map_end) ||
        map_end > UINTPTR_MAX)
        return AIOS_MEMORY_MAP_ADDRESS_OVERFLOW;

    /*
     * Validate every range and reject overlapping descriptors. Overlaps
     * would make usable-RAM accounting ambiguous and could double-allocate
     * physical pages in a future allocator.
     */
    for (i = 0; i < boot_info->memory_map_entries; ++i) {
        aios_memory_region_t current;
        uint64_t current_end;
        if (!read_region(boot_info, i, &current))
            return AIOS_MEMORY_MAP_ADDRESS_OVERFLOW;
        if (current.length == 0 ||
            !add_u64(current.base, current.length, &current_end))
            return AIOS_MEMORY_MAP_REGION_OVERFLOW;

        for (j = 0; j < i; ++j) {
            aios_memory_region_t previous;
            uint64_t previous_end;
            if (!read_region(boot_info, j, &previous))
                return AIOS_MEMORY_MAP_ADDRESS_OVERFLOW;
            if (!add_u64(previous.base, previous.length, &previous_end))
                return AIOS_MEMORY_MAP_REGION_OVERFLOW;
            if (current.base < previous_end && previous.base < current_end)
                return AIOS_MEMORY_MAP_BAD_LAYOUT;
        }

        if (current.type == AIOS_MEMORY_USABLE) {
            if (!add_u64(result.usable_bytes, current.length,
                         &result.usable_bytes))
                return AIOS_MEMORY_MAP_TOTAL_OVERFLOW;
            ++result.usable_region_count;
        }
        ++result.region_count;
    }

    *summary = result;
    return AIOS_MEMORY_MAP_OK;
}
