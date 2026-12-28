#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../include/memory_map.h"

static aios_boot_info_t make_info(const aios_memory_region_t *regions,
                                  uint64_t count) {
    aios_boot_info_t info;
    memset(&info, 0, sizeof(info));
    info.magic = AIOS_BOOT_INFO_MAGIC;
    info.version = AIOS_BOOT_INFO_VERSION;
    info.structure_size = sizeof(info);
    info.memory_map_address = (uint64_t)(uintptr_t)regions;
    info.memory_map_entries = count;
    info.memory_map_entry_size = sizeof(*regions);
    return info;
}

int main(void) {
    aios_memory_region_t regions[] = {
        {0x100000, 0x300000, AIOS_MEMORY_USABLE, 0},
        {0x400000, 0x100000, AIOS_MEMORY_RESERVED, 0},
        {0x500000, 0x200000, AIOS_MEMORY_USABLE, 0}
    };
    aios_memory_map_summary_t summary = {0, 0, 0};
    aios_boot_info_t info = make_info(regions, 3);

    assert(aios_memory_map_analyze(&info, &summary) == AIOS_MEMORY_MAP_OK);
    assert(summary.region_count == 3);
    assert(summary.usable_region_count == 2);
    assert(summary.usable_bytes == 0x500000);

    info.memory_map_entry_size = sizeof(aios_memory_region_t) - 1;
    assert(aios_memory_map_analyze(&info, &summary) ==
           AIOS_MEMORY_MAP_BAD_LAYOUT);

    info = make_info(regions, 1);
    regions[0].base = UINT64_MAX - 0x10;
    regions[0].length = 0x20;
    assert(aios_memory_map_analyze(&info, &summary) ==
           AIOS_MEMORY_MAP_REGION_OVERFLOW);

    info = make_info(regions, 3);
    regions[0].base = 0x100000;
    regions[0].length = UINT64_MAX;
    regions[0].type = AIOS_MEMORY_USABLE;
    regions[1].base = 0x200000;
    regions[1].length = 1;
    regions[1].type = AIOS_MEMORY_USABLE;
    assert(aios_memory_map_analyze(&info, &summary) ==
           AIOS_MEMORY_MAP_TOTAL_OVERFLOW);

    puts("x86-64 memory map tests passed");
    return 0;
}
