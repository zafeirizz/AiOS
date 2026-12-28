#include <stddef.h>
#include <stdint.h>
#include "../include/frame_allocator.h"
#include "../include/memory_map.h"

static int add_u64(uint64_t a, uint64_t b, uint64_t *out) {
    if (UINT64_MAX - a < b) return 0;
    *out = a + b;
    return 1;
}

static int read_region(const aios_boot_info_t *info, uint64_t index,
                       aios_memory_region_t *region) {
    uint64_t offset, address;
    const uint8_t *source;
    uint8_t *destination;
    size_t i;

    if (index != 0 && info->memory_map_entry_size >
        UINT64_MAX / index) return 0;
    offset = index * info->memory_map_entry_size;
    if (!add_u64(info->memory_map_address, offset, &address) ||
        address > UINTPTR_MAX) return 0;

    source = (const uint8_t *)(uintptr_t)address;
    destination = (uint8_t *)region;
    for (i = 0; i < sizeof(*region); ++i) destination[i] = source[i];
    return 1;
}

static void set_used(uint8_t *bitmap, uint64_t frame) {
    bitmap[frame >> 3] |= (uint8_t)(1u << (frame & 7u));
}

static void set_free(uint8_t *bitmap, uint64_t frame) {
    bitmap[frame >> 3] &= (uint8_t)~(1u << (frame & 7u));
}

static int is_used(const uint8_t *bitmap, uint64_t frame) {
    return (bitmap[frame >> 3] & (uint8_t)(1u << (frame & 7u))) != 0;
}

static aios_frame_allocator_status_t reserve_range(
    uint8_t *bitmap, uint64_t frame_count,
    const aios_physical_range_t *range) {
    uint64_t end, first, last, frame;

    if (range->length == 0 || !add_u64(range->base, range->length, &end))
        return AIOS_FRAME_ALLOCATOR_ADDRESS_OVERFLOW;

    first = range->base / AIOS_PAGE_SIZE;
    if (end > UINT64_MAX - (AIOS_PAGE_SIZE - 1))
        last = frame_count;
    else
        last = (end + AIOS_PAGE_SIZE - 1) / AIOS_PAGE_SIZE;
    if (first > frame_count) first = frame_count;
    if (last > frame_count) last = frame_count;

    for (frame = first; frame < last; ++frame) set_used(bitmap, frame);
    return AIOS_FRAME_ALLOCATOR_OK;
}

aios_frame_allocator_status_t
aios_frame_allocator_init(aios_frame_allocator_t *allocator,
                          uint8_t *bitmap, size_t bitmap_size,
                          const aios_boot_info_t *boot_info,
                          const aios_physical_range_t *reserved,
                          size_t reserved_count) {
    aios_memory_map_summary_t summary;
    uint64_t max_end = 0, frame_count, required_bytes, i, frame;
    size_t bytes;
    aios_memory_map_status_t map_status;

    if (allocator == NULL || bitmap == NULL || boot_info == NULL ||
        (reserved_count != 0 && reserved == NULL))
        return AIOS_FRAME_ALLOCATOR_BAD_ARGUMENT;

    map_status = aios_memory_map_analyze(boot_info, &summary);
    if (map_status != AIOS_MEMORY_MAP_OK)
        return AIOS_FRAME_ALLOCATOR_BAD_MEMORY_MAP;

    for (i = 0; i < boot_info->memory_map_entries; ++i) {
        aios_memory_region_t region;
        uint64_t end;
        if (!read_region(boot_info, i, &region) ||
            !add_u64(region.base, region.length, &end))
            return AIOS_FRAME_ALLOCATOR_BAD_MEMORY_MAP;
        /* The bitmap only needs indices through the highest usable frame.
         * Reserved/MMIO ranges above RAM must not inflate its size. */
        if (region.type == AIOS_MEMORY_USABLE && end > max_end)
            max_end = end;
    }

    if (max_end == 0) return AIOS_FRAME_ALLOCATOR_BAD_MEMORY_MAP;
    if (max_end > UINT64_MAX - (AIOS_PAGE_SIZE - 1))
        return AIOS_FRAME_ALLOCATOR_ADDRESS_OVERFLOW;
    frame_count = (max_end + AIOS_PAGE_SIZE - 1) / AIOS_PAGE_SIZE;
    if (frame_count > UINT64_MAX - 7)
        return AIOS_FRAME_ALLOCATOR_ADDRESS_OVERFLOW;
    required_bytes = (frame_count + 7) / 8;
    if ((uint64_t)(size_t)required_bytes != required_bytes ||
        required_bytes > bitmap_size)
        return AIOS_FRAME_ALLOCATOR_BITMAP_TOO_SMALL;

    bytes = (size_t)required_bytes;
    for (i = 0; i < bytes; ++i) bitmap[i] = 0xFF;

    for (i = 0; i < boot_info->memory_map_entries; ++i) {
        aios_memory_region_t region;
        uint64_t end, first, last;
        if (!read_region(boot_info, i, &region) ||
            !add_u64(region.base, region.length, &end))
            return AIOS_FRAME_ALLOCATOR_BAD_MEMORY_MAP;
        if (region.type != AIOS_MEMORY_USABLE) continue;

        if (region.base > UINT64_MAX - (AIOS_PAGE_SIZE - 1))
            return AIOS_FRAME_ALLOCATOR_ADDRESS_OVERFLOW;
        first = (region.base + AIOS_PAGE_SIZE - 1) / AIOS_PAGE_SIZE;
        last = end / AIOS_PAGE_SIZE;
        if (last > frame_count) last = frame_count;
        for (frame = first; frame < last; ++frame) set_free(bitmap, frame);
    }

    for (i = 0; i < reserved_count; ++i) {
        aios_frame_allocator_status_t status =
            reserve_range(bitmap, frame_count, &reserved[i]);
        if (status != AIOS_FRAME_ALLOCATOR_OK) return status;
    }

    allocator->bitmap = bitmap;
    allocator->frame_count = frame_count;
    allocator->free_frames = 0;
    for (frame = 0; frame < frame_count; ++frame)
        if (!is_used(bitmap, frame)) ++allocator->free_frames;

    return AIOS_FRAME_ALLOCATOR_OK;
}

aios_frame_allocator_status_t
aios_frame_allocator_alloc(aios_frame_allocator_t *allocator,
                           uint64_t *physical_address) {
    uint64_t frame;

    if (allocator == NULL || allocator->bitmap == NULL ||
        physical_address == NULL)
        return AIOS_FRAME_ALLOCATOR_BAD_ARGUMENT;
    if (allocator->free_frames == 0)
        return AIOS_FRAME_ALLOCATOR_OUT_OF_MEMORY;

    for (frame = 0; frame < allocator->frame_count; ++frame) {
        if (!is_used(allocator->bitmap, frame)) {
            set_used(allocator->bitmap, frame);
            --allocator->free_frames;
            *physical_address = frame * AIOS_PAGE_SIZE;
            return AIOS_FRAME_ALLOCATOR_OK;
        }
    }

    return AIOS_FRAME_ALLOCATOR_OUT_OF_MEMORY;
}
