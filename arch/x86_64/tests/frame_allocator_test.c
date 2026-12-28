#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../include/frame_allocator.h"

int main(void) {
    aios_memory_region_t regions[] = {
        {0x0000, 0x10000, AIOS_MEMORY_RESERVED, 0},
        {0x10000, 0x10000, AIOS_MEMORY_USABLE, 0},
        {0x20000, 0x10000, AIOS_MEMORY_RESERVED, 0},
        {0x30000, 0x20000, AIOS_MEMORY_USABLE, 0},
        {0x100000000, 0x1000, AIOS_MEMORY_RESERVED, 0}
    };
    aios_boot_info_t boot = {0};
    aios_physical_range_t reserved[] = {
        {0x10000, 0x1000}, /* kernel page */
        {0x30000, 0x2000}  /* loader/boot data */
    };
    uint8_t bitmap[16];
    aios_frame_allocator_t allocator;
    uint64_t page = UINT64_MAX;
    uint64_t expected_free = 16 + 32 - 1 - 2;

    boot.magic = AIOS_BOOT_INFO_MAGIC;
    boot.version = AIOS_BOOT_INFO_VERSION;
    boot.structure_size = sizeof(boot);
    boot.memory_map_address = (uint64_t)(uintptr_t)regions;
    boot.memory_map_entries = sizeof(regions) / sizeof(regions[0]);
    boot.memory_map_entry_size = sizeof(regions[0]);

    memset(bitmap, 0, sizeof(bitmap));
    assert(aios_frame_allocator_init(&allocator, bitmap, sizeof(bitmap),
        &boot, reserved, sizeof(reserved) / sizeof(reserved[0])) ==
        AIOS_FRAME_ALLOCATOR_OK);
    assert(allocator.frame_count == 80);
    assert(allocator.free_frames == expected_free);

    /* Allocation starts at the first free page, skipping the reserved page. */
    assert(aios_frame_allocator_alloc(&allocator, &page) ==
           AIOS_FRAME_ALLOCATOR_OK);
    assert(page == 0x11000);
    assert(allocator.free_frames == expected_free - 1);

    /* The second usable range has its first two pages reserved. */
    while (page < 0x30000)
        assert(aios_frame_allocator_alloc(&allocator, &page) ==
               AIOS_FRAME_ALLOCATOR_OK);
    assert(page >= 0x32000);

    assert(aios_frame_allocator_init(&allocator, bitmap, 1, &boot,
        reserved, sizeof(reserved) / sizeof(reserved[0])) ==
        AIOS_FRAME_ALLOCATOR_BITMAP_TOO_SMALL);

    assert(aios_frame_allocator_alloc(NULL, &page) ==
           AIOS_FRAME_ALLOCATOR_BAD_ARGUMENT);

    /* Low conventional memory and the kernel image must never be returned. */
    {
        aios_memory_region_t low_regions[] = {
            {0x000000, 0x100000, AIOS_MEMORY_USABLE, 0},
            {0x100000, 0x010000, AIOS_MEMORY_USABLE, 0},
            {0x110000, 0x001000, AIOS_MEMORY_RESERVED, 0}
        };
        aios_boot_info_t low_boot = {0};
        aios_physical_range_t low_reserved[] = {
            {0x000000, 0x100000},
            {0x100000, 0x001000}
        };
        uint8_t low_bitmap[40];
        aios_frame_allocator_t low_allocator;
        uint64_t low_page = 0;

        low_boot.magic = AIOS_BOOT_INFO_MAGIC;
        low_boot.version = AIOS_BOOT_INFO_VERSION;
        low_boot.structure_size = sizeof(low_boot);
        low_boot.memory_map_address = (uint64_t)(uintptr_t)low_regions;
        low_boot.memory_map_entries =
            sizeof(low_regions) / sizeof(low_regions[0]);
        low_boot.memory_map_entry_size = sizeof(low_regions[0]);

        assert(aios_frame_allocator_init(&low_allocator, low_bitmap,
            sizeof(low_bitmap), &low_boot, low_reserved,
            sizeof(low_reserved) / sizeof(low_reserved[0])) ==
            AIOS_FRAME_ALLOCATOR_OK);
        assert(low_allocator.free_frames == 15);
        assert(aios_frame_allocator_alloc(&low_allocator, &low_page) ==
               AIOS_FRAME_ALLOCATOR_OK);
        assert(low_page == 0x101000);
    }

    puts("AiOS frame allocator tests passed.");
    return 0;
}
