#include <stddef.h>
#include <stdint.h>
#include "../include/memory_map.h"

static int add_u64(uint64_t a, uint64_t b, uint64_t *result) {
    if (UINT64_MAX - a < b) return 0;
    *result = a + b;
    return 1;
}

aios_memory_map_status_t
aios_memory_map_analyze(const aios_boot_info_t *boot_info,
                        aios_memory_map_summary_t *summary) {
    uint64_t bytes;
    uint64_t end;
    uint64_t i;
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
        !add_u64(boot_info->memory_map_address, bytes, &end) ||
        end > UINTPTR_MAX)
        return AIOS_MEMORY_MAP_ADDRESS_OVERFLOW;

    (void)end;
    for (i = 0; i < boot_info->memory_map_entries; ++i) {
        const uint8_t *record = (const uint8_t *)(uintptr_t)
            (boot_info->memory_map_address +
             i * boot_info->memory_map_entry_size);
        const aios_memory_region_t *region =
            (const aios_memory_region_t *)(const void *)record;

        if (region->length == 0 ||
            !add_u64(region->base, region->length, &end))
            return AIOS_MEMORY_MAP_REGION_OVERFLOW;

        if (region->type == AIOS_MEMORY_USABLE) {
            if (!add_u64(result.usable_bytes, region->length,
                         &result.usable_bytes))
                return AIOS_MEMORY_MAP_TOTAL_OVERFLOW;
            ++result.usable_region_count;
        }
        ++result.region_count;
    }

    *summary = result;
    return AIOS_MEMORY_MAP_OK;
}
