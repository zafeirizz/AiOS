#ifndef AIOS_X86_64_FRAME_ALLOCATOR_H
#define AIOS_X86_64_FRAME_ALLOCATOR_H

#include <stddef.h>
#include <stdint.h>
#include "boot_protocol.h"

#define AIOS_PAGE_SIZE UINT64_C(4096)

typedef struct {
    uint64_t base;
    uint64_t length;
} aios_physical_range_t;

typedef enum {
    AIOS_FRAME_ALLOCATOR_OK = 0,
    AIOS_FRAME_ALLOCATOR_BAD_ARGUMENT,
    AIOS_FRAME_ALLOCATOR_BAD_MEMORY_MAP,
    AIOS_FRAME_ALLOCATOR_ADDRESS_OVERFLOW,
    AIOS_FRAME_ALLOCATOR_BITMAP_TOO_SMALL,
    AIOS_FRAME_ALLOCATOR_OUT_OF_MEMORY
} aios_frame_allocator_status_t;

typedef struct {
    uint8_t *bitmap;
    uint64_t frame_count;
    uint64_t free_frames;
} aios_frame_allocator_t;

/*
 * Initialize a bitmap-backed physical page allocator.
 *
 * The bitmap is supplied by the caller and must itself be reserved in the
 * supplied ranges. Only complete pages inside AIOS_MEMORY_USABLE regions
 * become allocatable. Every reserved range is rounded outward to page
 * boundaries. The boot-info map must already be mapped and readable.
 */
aios_frame_allocator_status_t
aios_frame_allocator_init(aios_frame_allocator_t *allocator,
                          uint8_t *bitmap, size_t bitmap_size,
                          const aios_boot_info_t *boot_info,
                          const aios_physical_range_t *reserved,
                          size_t reserved_count);

/* Allocate one 4 KiB page. Returns its physical base address. */
aios_frame_allocator_status_t
aios_frame_allocator_alloc(aios_frame_allocator_t *allocator,
                           uint64_t *physical_address);

#endif
